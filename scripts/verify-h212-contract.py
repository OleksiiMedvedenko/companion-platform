"""Verify the frozen legacy wire and explicit expression extension, offline."""
from copy import deepcopy
import hashlib
import json
from pathlib import Path
import re
from jsonschema import Draft202012Validator, FormatChecker

ROOT = Path(__file__).resolve().parents[1]
LEGACY = ROOT / "contracts/device/v1"
EXTENSION = ROOT / "contracts/device/v1-expressions"
# Faces of the H3 contract. An H2 robot must get a face that it knows in their place.
LATER = {"crying": "sad", "offended": "skeptical"}


def revision(folder, paths):
    expected, *entries = (folder / "REVISION.sha256").read_text(encoding="ascii").splitlines()
    actual = [f"{hashlib.sha256((folder / name).read_bytes()).hexdigest()}  {name}" for name in paths]
    if entries != actual or hashlib.sha256(("\n".join(actual) + "\n").encode("ascii")).hexdigest() != expected:
        raise ValueError(f"Wire revision drift: {folder.name}")
    return expected


def main():
    old = revision(LEGACY, ["display.schema.json", "message.schema.json", "WIRE.md", "../../v1/reaction-command.schema.json"])
    current = revision(EXTENSION, ["BASE.sha256", "expression.schema.json", "WIRE.md"])
    if old != (EXTENSION / "BASE.sha256").read_text(encoding="ascii").strip() or current == old:
        raise ValueError("Invalid extension base")
    source = (ROOT / "firmware/device/DeviceWire.hpp").read_text(encoding="utf-8")
    if f'wireRevision[] = "{current}"' not in source or f'wireRevision[] = "{old}"' not in source:
        raise ValueError("Firmware revision drift")
    schema = json.loads((EXTENSION / "expression.schema.json").read_text(encoding="utf-8"))
    Draft202012Validator.check_schema(schema)
    validator = Draft202012Validator(schema, format_checker=FormatChecker())
    poses = schema["properties"]["command"]["properties"]["pose"]["enum"]
    table = re.findall(r'\{"([a-z]+)", studio::Expression::([a-z]+)\}',
                       (ROOT / "firmware/device/ExpressionWire.hpp").read_text(encoding="utf-8"))
    host = (ROOT / "src/Companion.Host/Contracts/Device/ExpressionExchange.cs").read_text(encoding="utf-8")
    host_poses = re.findall(r'"([a-z]+)"', host.split("IsPose(string? pose) =>", 1)[1].split(";", 1)[0])
    settings = (ROOT / "src/Companion.Host/Device/GatewaySettings.cs").read_text(encoding="utf-8")
    if host_poses != [*poses, *LATER] or f'ExpressionWireRevision = "{current}"' not in settings:
        raise ValueError("Host expression contract drift")
    session = (ROOT / "src/Companion.Host/Device/GatewaySession.cs").read_text(encoding="utf-8")
    swap = "if (scene is not { Feels: true }) pose = pose switch { " + "".join(f'"{new}" => "{old_pose}", ' for new, old_pose in LATER.items()) + "_ => pose };"
    if swap not in session or not set(LATER.values()) <= set(poses):
        raise ValueError("A later face could reach an H2 robot")
    web = (ROOT / "src/Companion.Web/server/physicalDevice.mjs").read_text(encoding="utf-8")
    if re.findall(r'"([a-z]+)"', web.split("const poses = [", 1)[1].split("];", 1)[0]) != [*poses, *LATER]:
        raise ValueError("Studio allowlist drift")
    if len(poses) != 12 or table != [(pose, pose) for pose in [*poses, *LATER]] or len(set(poses)) != 12:
        raise ValueError("Pose table drift")
    frame = {"v": 1, "type": "device.expression", "sessionId": "93db54b9-8839-4051-977a-4a46ec649263",
             "seq": 4, "anchorSeq": 2, "remainingMs": 1890,
             "command": {"v": 1, "type": "device.expression", "id": "7971a6df-7014-42f4-9984-69657fb65e38",
                         "correlationId": "0672c2d4-44ae-47cc-870c-2c3cad78c499",
                         "issuedAt": "2026-12-19T12:00:00Z", "ttlMs": 2000, "outputGeneration": 0, "pose": "neutral"}}
    for pose in poses:
        example = deepcopy(frame)
        example["command"]["pose"] = pose
        validator.validate(example)
    cases = [
        ("type", "device.reaction"), ("remainingMs", 10), ("remainingMs", 2001), ("seq", 0),
        ("anchorSeq", 4294967296), ("sessionId", "00000000-0000-0000-0000-000000000000"),
        ("command.pose", "Happy"), ("command.pose", "motor"), ("command.pose", 2),
        ("command.ttlMs", 2001), ("command.type", "device.reaction"),
        ("command.outputGeneration", 9007199254740992), ("command.issuedAt", "2026-12-19T12:00:00+01:00"),
        ("command.duration", 100), ("unknown", True), ("command.id", "invalid"),
    ]
    for name, value in cases:
        target = example = deepcopy(frame)
        *parents, key = name.split(".")
        for parent in parents:
            target = target[parent]
        target[key] = value
        if validator.is_valid(example):
            raise ValueError(f"Unexpected acceptance: {name}")
    print(f"PASS legacy {old[:12]}, expression {current[:12]}, 12 pose schemas, {len(cases)} negatives")


if __name__ == "__main__":
    main()
