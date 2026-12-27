"""Loopback-only test harness. No application server, device, model or LAN access.
Optional test dependencies used here: websockets 16.0, cryptography 50.0.0,
jsonschema 4.26.0. Native typed probe path is supplied by the developer.
"""
import argparse
import asyncio
from copy import deepcopy
from datetime import datetime, timedelta, timezone
import hmac
from http import HTTPStatus
import ipaddress
import json
import logging
import random
from pathlib import Path
import runpy
import secrets
import ssl
import subprocess
import tempfile
import uuid

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.x509.oid import NameOID, ExtendedKeyUsageOID
from jsonschema.exceptions import ValidationError
from websockets.asyncio.server import serve
from websockets.asyncio.client import connect
from websockets.exceptions import ConnectionClosed, InvalidStatus

HERE = Path(__file__).resolve().parent
SCHEMA = runpy.run_path(str(HERE / "verify-h2-session.py"))
TRACE = SCHEMA["load"]("session.example.json")
CHECK = SCHEMA["validator"]()
WIRE = "/device/v1/ws"


def require(condition, label):
    if not condition:
        raise ValueError(label)


def decode(raw):
    return SCHEMA["strict_json"](raw, CHECK)


def certificate_contexts(folder):
    now = datetime.now(timezone.utc)
    ca_key = ec.generate_private_key(ec.SECP256R1())
    ca_name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, "Companion ephemeral test CA")])
    def builder(subject, issuer, key):
        return (x509.CertificateBuilder().subject_name(subject).issuer_name(issuer)
                .public_key(key.public_key()).serial_number(x509.random_serial_number())
                .not_valid_before(now - timedelta(minutes=5)).not_valid_after(now + timedelta(hours=1)))
    ca = (builder(ca_name, ca_name, ca_key).add_extension(x509.BasicConstraints(ca=True, path_length=0), True)
          .add_extension(x509.KeyUsage(False, False, False, False, False, True, True, False, False), True)
          .sign(ca_key, hashes.SHA256()))
    leaf_key = ec.generate_private_key(ec.SECP256R1())
    leaf = (builder(x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, "Companion ephemeral loopback")]), ca_name, leaf_key)
            .add_extension(x509.BasicConstraints(ca=False, path_length=None), True)
            .add_extension(x509.SubjectAlternativeName([x509.IPAddress(ipaddress.IPv4Address("127.0.0.1"))]), False)
            .add_extension(x509.ExtendedKeyUsage([ExtendedKeyUsageOID.SERVER_AUTH]), False)
            .sign(ca_key, hashes.SHA256()))
    ca_path, leaf_path, key_path = (folder / name for name in ("ca.pem", "leaf.pem", "key.pem"))
    ca_path.write_bytes(ca.public_bytes(serialization.Encoding.PEM))
    leaf_path.write_bytes(leaf.public_bytes(serialization.Encoding.PEM))
    key_path.touch(mode=0o600)
    key_path.write_bytes(leaf_key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
    server = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    server.minimum_version = ssl.TLSVersion.TLSv1_2
    server.load_cert_chain(leaf_path, key_path)
    client = ssl.create_default_context(cafile=str(ca_path))
    client.minimum_version = ssl.TLSVersion.TLSv1_2
    return server, client


class Native:
    def __init__(self, path):
        self.process = subprocess.Popen([str(path)], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def raw(self, *parts):
        self.process.stdin.write(" ".join(str(int(x)) if isinstance(x, bool) else str(x) for x in parts) + "\n")
        self.process.stdin.flush()
        line = self.process.stdout.readline()
        if not line:
            raise ValueError("Native probe terminated")
        return line.strip()

    def step(self, *parts):
        return int(self.raw(*parts))

    def close(self):
        self.process.stdin.close()
        self.process.stdout.close()
        if self.process.wait(timeout=5):
            raise ValueError("Native probe failed")


def with_session(session, host):
    trace = deepcopy(TRACE)
    for frame in trace[1:]:
        frame["sessionId"] = session
    trace[1]["hostId"] = host
    return trace


async def exchange(uri, context, header, native):
    async with connect(uri, ssl=context, additional_headers=header, proxy=None, compression=None,
                       max_size=4096, max_queue=16, ping_interval=None, close_timeout=1) as ws:
        hello = TRACE[0]
        require(native.step("start", 0, hello["deviceId"], hello["bootId"]) == 1, "Native start")
        await ws.send(json.dumps(hello))
        welcome = decode(await ws.recv())
        session, host = welcome["sessionId"], welcome["hostId"]
        trace = with_session(session, host)
        require(welcome == trace[1], "Welcome identity/hash")
        require(native.step("welcome", 10, session, hello["deviceId"], hello["bootId"], host, welcome["seq"]) == 1, "Native welcome")
        require(native.step("heartbeat", 20) == trace[2]["seq"], "Native heartbeat sequence")
        await ws.send(json.dumps(trace[2]))
        echo = decode(await ws.recv())
        require(echo == trace[3] and native.step("echo", 30, session, echo["seq"], echo["anchorSeq"]) == 1, "Heartbeat")
        for control_index in (4, 9):
            control = decode(await ws.recv())
            require(control == trace[control_index], "Control fixture")
            now = 40 if control_index == 4 else 80
            require(native.step("control", now, session, control["seq"], control["controlRevision"], control["outputGeneration"],
                                control["armed"], control["stopped"], control["muted"]) == 1, "Native control")
            if control_index == 9:
                require(native.step("visible", now) == 0, "Stop did not clear")
            ack = trace[control_index + 1]
            require(native.step("send", now) == ack["seq"], "Control ACK sequence")
            await ws.send(json.dumps(ack))
            if control_index == 9:
                break
            require(native.step("send", 41) == trace[6]["seq"], "Touch sequence")
            await ws.send(json.dumps(trace[6]))
            reaction = decode(await ws.recv())
            require(reaction == trace[7], "Reaction fixture")
            command = reaction["command"]
            require(native.step("reaction", 50, session, reaction["seq"], command["id"], command["correlationId"],
                                reaction["anchorSeq"], reaction["remainingMs"], command["outputGeneration"], 2) == 0, "Native admission")
            require(native.step("visible", 50) == 0, "Admission is not display")
            dots = native.step("frame", 60)
            require(dots > 0 and native.step("visible", 60) == 1, "Native geometric renderer")
            require(native.step("send", 60) == trace[8]["seq"], "Display ACK sequence")
            await ws.send(json.dumps(trace[8]))
        try:
            await ws.recv()
        except ConnectionClosed as closed:
            require(closed.code == 1000, "Normal close")
        else:
            raise ValueError("Unexpected extra frame")
        require(native.step("close", 81) == 0, "Native disconnect clear")
        return session, dots


async def exchange_json(uri, context, header, native):
    """The native device now consumes and emits the wire JSON itself."""
    async with connect(uri, ssl=context, additional_headers=header, proxy=None, compression=None,
                       max_size=4096, max_queue=16, ping_interval=None, close_timeout=1) as ws:
        hello = TRACE[0]
        async def send_native(expected, *action):
            raw = native.raw(*action)
            actual = decode(raw)
            require(actual == expected, "Native outbound JSON differs from expected frame")
            await ws.send(raw)
        await send_native(hello, "start", 0, hello["deviceId"], hello["bootId"])
        raw = await ws.recv(); welcome = decode(raw)
        session, host = welcome["sessionId"], welcome["hostId"]
        trace = with_session(session, host)
        require(welcome == trace[1] and native.raw("receive", 10, raw) == "OK", "Native welcome JSON")
        hb = trace[2]
        await send_native(hb, "heartbeat", 20, hb["uptimeMs"], hb["freeHeap"], hb["freePsram"])
        raw = await ws.recv()
        require(decode(raw) == trace[3] and native.raw("receive", 30, raw) == "OK", "Native echo JSON")
        raw = await ws.recv()
        require(decode(raw) == trace[4], "Arm")
        await send_native(trace[5], "receive", 40, raw)
        tap = trace[6]
        await send_native(tap, "touch", 41, tap["eventId"], tap["uptimeMs"])
        raw = await ws.recv()
        require(decode(raw) == trace[7] and native.raw("receive", 50, raw) == "OK", "Admission is not ACK")
        require(native.raw("visible", 50) == "0", "No display at admission")
        await send_native(trace[8], "render", 60)
        require(native.raw("visible", 60) == "1", "Rendered")
        raw = await ws.recv()
        require(decode(raw) == trace[9], "Stop")
        await send_native(trace[10], "receive", 80, raw)
        require(native.raw("visible", 80) == "0", "Hard-cut neutral")
        try:
            await ws.recv()
        except ConnectionClosed as closed:
            require(closed.code == 1000, "Normal close")
        else:
            raise ValueError("Unexpected extra frame")
        require(native.raw("close", 81) == "OK" and native.raw("visible", 81) == "0", "Disconnect")
        return session, 1


async def exchange_pump(uri, context, header, native):
    """Same TLS mock; real C++ bounded dual-owner bridge with simulated screen."""
    async with connect(uri, ssl=context, additional_headers=header, proxy=None, compression=None,
                       max_size=4096, max_queue=16, ping_interval=None, close_timeout=1) as ws:
        async def send_native(expected, *action):
            raw = native.raw(*action)
            require(decode(raw) == expected, "Pump frame identity/order")
            await ws.send(raw)
        hello = TRACE[0]
        await send_native(hello, "start", 0, hello["deviceId"], hello["bootId"])
        raw = await ws.recv(); welcome = decode(raw)
        session, host = welcome["sessionId"], welcome["hostId"]
        trace = with_session(session, host)
        require(welcome == trace[1], "Welcome")
        await send_native(trace[2], "receive", 100, raw)
        raw = await ws.recv()
        require(decode(raw)==trace[3] and native.raw("receive",110,raw)=="OK","Heartbeat echo")
        raw = await ws.recv()
        require(decode(raw)==trace[4],"Arm")
        await send_native(trace[5],"receive",115,raw)
        await send_native(trace[6],"touch",120,trace[6]["eventId"])
        raw = await ws.recv()
        require(decode(raw)==trace[7],"Reaction")
        await send_native(trace[8],"receive",130,raw)
        require(native.raw("visible",130)=="1","Submitted geometry")
        raw = await ws.recv()
        require(decode(raw)==trace[9],"Stop")
        await send_native(trace[10],"receive",140,raw)
        require(native.raw("visible",140)=="0","Hard-cut neutral")
        try:
            await ws.recv()
        except ConnectionClosed as closed:
            require(closed.code==1000,"Normal close")
        else:
            raise ValueError("Unexpected frame")
        require(native.raw("close",141)=="OK" and native.raw("visible",141)=="0","Disconnect")
        return session, 1


def native_codec_checks(native):
    direction = lambda frame: frame["type"].startswith("gateway.") or frame["type"] == "device.reaction"
    accepted = 0
    for frame in TRACE:
        expected = "OK" if direction(frame) else "REJECT"
        require(native.raw("decode", 0, json.dumps(frame)) == expected, "C++ frame direction/schema")
        accepted += expected == "OK"
    rejected = 0
    for index, key, value in SCHEMA["load"]("session.cases.json"):
        frame = deepcopy(TRACE[index])
        if not direction(frame):
            continue
        frame[key] = value
        require(native.raw("decode", 0, json.dumps(frame)) == "REJECT", "C++ invalid schema fixture")
        rejected += 1
    frame = TRACE[7]
    raw = json.dumps(frame, separators=(",", ":"))
    for invalid in [raw.replace('"v":1', '"v":1,"\\u0076":1',1), raw.replace('"ttlMs":2000','"ttlMs":2000.0'),
                    raw.replace('2026-12-14','2026-02-30'), raw + ' garbage', raw.replace('"emotion":"happy"','"emotion":"neutral"'),
                    ' ' * 4097, raw.replace('"remainingMs":1890','"remainingMs":1e3')]:
        require(native.raw("decode", 0, invalid) == "REJECT", "C++ duplicate, numeric, date, encoding or pose")
        rejected += 1
    require(native.raw("decode", 0, raw.replace('"v":1','"\\u0076":1',1)) == "OK", "ASCII key escape")
    print(f"PASS native JSON codec: {accepted} gateway frames, {len(TRACE)-accepted} wrong directions, {rejected} invalid mutations")
    rng = random.Random(44)
    frames = [json.dumps(frame, separators=(",", ":")) for frame in TRACE]
    for i in range(2000):
        source = rng.choice(frames)
        at = rng.randrange(len(source))
        char = rng.choice('}{[]"\\:ABCDE019 ,+-.')
        altered = source[:at] + char + source[at + (i % 2):]
        require(native.raw("decode", 0, altered) in ("OK", "REJECT"), "Native parser mutation survival")
    print("PASS 2000 deterministic altered JSON inputs")


async def run(path, json_device=False, pump=False):
    host = str(uuid.uuid4())
    token = "Bearer " + secrets.token_hex(32)
    header = {"Authorization": token}
    completions = []
    async def preupgrade(connection, request):
        if request.path != WIRE:
            return connection.respond(HTTPStatus.NOT_FOUND, "Not found\n")
        values = request.headers.get_all("Authorization")
        if len(values) != 1 or not hmac.compare_digest(values[0].encode("utf-8"), token.encode("utf-8")):
            return connection.respond(HTTPStatus.UNAUTHORIZED, "Unauthorized\n")
        return None

    async def server(ws):
        session = str(uuid.uuid4())
        trace = with_session(session, host)
        try:
            for i, frame in enumerate(trace):
                if frame["type"].startswith("gateway.") or frame["type"] == "device.reaction":
                    await ws.send(json.dumps(frame))
                    continue
                raw = await asyncio.wait_for(ws.recv(), 2)
                if not isinstance(raw, str):
                    await ws.close(1003, "Text required")
                    return
                received = decode(raw)
                if received != frame:
                    await ws.close(1008, "Fixture/order/identity")
                    return
            completions.append(session)
        except (ValueError, ValidationError, RecursionError):
            await ws.close(1008, "Invalid frame")
        except asyncio.TimeoutError:
            await ws.close(1008, "Timeout")
        except ConnectionClosed:
            pass

    # No OS trust store changes. Temp directory and private keys disappear on exit.
    with tempfile.TemporaryDirectory(prefix="companion-wss-", dir=HERE.parent.parent) as tmp:
        server_tls, client_tls = certificate_contexts(Path(tmp))
        logger = logging.getLogger("companion-wss-mock")
        logger.setLevel(logging.CRITICAL)
        async with serve(server, "127.0.0.1", 0, ssl=server_tls, process_request=preupgrade,
                         origins=[None], compression=None, max_size=4096, max_queue=16, ping_interval=None,
                         close_timeout=1, logger=logger) as service:
            port = service.sockets[0].getsockname()[1]
            uri = f"wss://127.0.0.1:{port}{WIRE}"
            native = Native(path)
            try:
                if json_device or pump: native_codec_checks(native)
                trial = exchange_pump if pump else exchange_json if json_device else exchange
                first, dots = await trial(uri, client_tls, header, native)
                second, again = await trial(uri, client_tls, header, native)
                require(first != second and dots == again and len(completions) == 2, "Fresh reconnect")
            finally:
                native.close()
            if pump: print("PASS WSS device pump x2, bounded bridge, simulated geometry ACK, Stop, fresh reconnect")
            else: print("PASS WSS native JSON fixture x2, actual C++ encode/decode, simulated draw ACK, Stop, fresh reconnect" if json_device else f"PASS WSS native fixture x2, {dots} dots, ACK after simulated draw, Stop, fresh reconnect")

            async def fail_upgrade(url, headers, status):
                try:
                    async with connect(url, ssl=client_tls, additional_headers=headers, proxy=None):
                        raise ValueError("Unexpected upgrade")
                except InvalidStatus as error:
                    require(error.response.status_code == status, "Wrong HTTP rejection")
            await fail_upgrade(uri, {}, 401)
            await fail_upgrade(uri, {"Authorization": "Bearer invalid"}, 401)
            await fail_upgrade(f"wss://127.0.0.1:{port}/health", header, 404)
            for ctx, kwargs in [(ssl.create_default_context(), {}), (client_tls, {"server_hostname": "wrong.invalid"})]:
                try:
                    async with connect(uri, ssl=ctx, additional_headers=header, proxy=None, **kwargs):
                        raise ValueError("Unexpected TLS trust")
                except ssl.SSLCertVerificationError:
                    pass
            print("PASS pre-upgrade auth x2, route isolation, untrusted CA and wrong SAN")

            async def fail_frame(raw, code, welcome=False):
                async with connect(uri, ssl=client_tls, additional_headers=header, proxy=None, close_timeout=1) as ws:
                    if welcome:
                        await ws.send(json.dumps(TRACE[0]))
                        first_message = decode(await ws.recv())
                        raw = raw(first_message)
                    await ws.send(raw)
                    try:
                        await ws.recv()
                    except ConnectionClosed as closed:
                        require(closed.code == code, f"Unexpected close {closed.code}, expected {code}")
                    else:
                        raise ValueError("Unexpected frame acceptance")
            await fail_frame('{"v":1,"v":1}', 1008)
            await fail_frame(b"binary", 1003)
            await fail_frame("x" * 4097, 1009)
            await fail_frame(lambda w: json.dumps(dict(TRACE[2], seq=1, sessionId=w["sessionId"])), 1008, True)
            await fail_frame(lambda w: json.dumps(dict(TRACE[2], sessionId=first)), 1008, True)
            require(len(completions) == 2, "Unexpected completed session")
            print("PASS duplicate JSON, binary, oversize, sequence and old-session rejection")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("native", type=Path, help="Compiled firmware/tests/session_trace_probe.cpp test executable")
    parser.add_argument("--json-device", action="store_true", help="Use device_wire_probe.cpp instead of typed bridge")
    parser.add_argument("--pump", action="store_true", help="Use device_pump_probe.cpp")
    args = parser.parse_args()
    asyncio.run(asyncio.wait_for(run(args.native.resolve(), args.json_device, args.pump), 30))
