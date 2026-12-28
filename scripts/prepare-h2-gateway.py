"""Explicit offline private identity preparation; never starts Host, modifies
OS trust/firewall or contacts anything. No Wi-Fi credentials requested/stored.
Requires the optional existing cryptography test package.
"""
import argparse
from datetime import datetime, timedelta, timezone
import hashlib
import ipaddress
import json
import os
from pathlib import Path
import secrets
import uuid

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.serialization import pkcs12
from cryptography.x509.oid import NameOID, ExtendedKeyUsageOID

ROOT=Path(__file__).resolve().parents[1]
NETWORKS=tuple(ipaddress.ip_network(n) for n in ("10.0.0.0/8","172.16.0.0/12","192.168.0.0/16"))
NAME="koko-gateway.local"


def private_address(text):
    ip=ipaddress.IPv4Address(text)
    if not any(ip in net for net in NETWORKS):
        raise ValueError("Select exactly the PC's private LAN IPv4, not a public/wildcard address.")
    return str(ip)


def identity_files(folder,address):
    address=private_address(address)
    now=datetime.now(timezone.utc)
    ca_key=ec.generate_private_key(ec.SECP256R1())
    ca_name=x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,"Companion private CA")])
    def builder(subject,issuer,key,days):
        return (x509.CertificateBuilder().subject_name(subject).issuer_name(issuer)
                .public_key(key.public_key()).serial_number(x509.random_serial_number())
                .not_valid_before(now-timedelta(minutes=10)).not_valid_after(now+timedelta(days=days)))
    ca=(builder(ca_name,ca_name,ca_key,30)
        .add_extension(x509.BasicConstraints(ca=True,path_length=0),True)
        .add_extension(x509.KeyUsage(False,False,False,False,False,True,True,False,False),True)
        .sign(ca_key,hashes.SHA256()))
    leaf_key=ec.generate_private_key(ec.SECP256R1())
    leaf=(builder(x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,NAME)]),ca_name,leaf_key,7)
          .add_extension(x509.BasicConstraints(ca=False,path_length=None),True)
          .add_extension(x509.KeyUsage(True,False,False,False,False,False,False,False,False),True)
          .add_extension(x509.SubjectAlternativeName([x509.DNSName(NAME)]),False)
          .add_extension(x509.ExtendedKeyUsage([ExtendedKeyUsageOID.SERVER_AUTH]),False)
          .sign(ca_key,hashes.SHA256()))
    # CA key intentionally not persisted. Regenerate a new pairing at expiry.
    pfx_password=secrets.token_urlsafe(32)
    pfx=pkcs12.serialize_key_and_certificates(b"Companion gateway",leaf_key,leaf,[ca],
            serialization.BestAvailableEncryption(pfx_password.encode("ascii")))
    device_id=str(uuid.uuid4())
    device,operator=secrets.token_hex(32),secrets.token_hex(32)
    digest=lambda t:hashlib.sha256(t.encode("ascii")).hexdigest()
    files={
        "ca.der":ca.public_bytes(serialization.Encoding.DER),
        "gateway.pfx":pfx,
        "gateway.json":json.dumps({"deviceAddress":address,"deviceId":device_id,
            "deviceTokenSha256":digest(device),"operatorTokenSha256":digest(operator),
            "certificatePfx":str(folder/"gateway.pfx"),"certificatePassword":pfx_password},indent=2).encode(),
        "device.json":json.dumps({"deviceId":device_id,"address":address,"port":5081,
            "expectedName":NAME,"deviceToken":device,"caDer":str(folder/"ca.der")},indent=2).encode(),
        "operator.json":json.dumps({"operatorToken":operator},indent=2).encode(),
    }
    return files


def generate(folder,address,final=None):
    address=private_address(address)
    folder=folder.resolve()
    if folder.is_relative_to(ROOT) or ROOT.is_relative_to(folder) or any(
        (parent/".git").exists() for parent in (folder,*folder.parents)
    ):
        raise ValueError("Private output must be outside any Git repository.")
    # Never overwrite existing credentials; inherited Windows ACL must be private.
    folder.mkdir(mode=0o700,parents=False,exist_ok=False)
    files=identity_files(final or folder,address)  # the files name the folder they will live in
    for name,payload in files.items():
        fd=os.open(folder/name,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600)
        with os.fdopen(fd,"wb") as stream:stream.write(payload)
    return folder


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--address",required=True)
    parser.add_argument("--out",type=Path,required=True,help="New private directory outside Git")
    args=parser.parse_args()
    folder=generate(args.out,args.address)
    print("Private identity created in",folder)
    print("No server started. Do not share files or install the CA into system trust.")

if __name__=="__main__":
    main()
