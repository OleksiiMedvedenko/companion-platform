"""Offline H213 schema and renderer checks. No device I/O."""
import argparse, importlib, json, subprocess, tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--contract-only",action="store_true")
    args=parser.parse_args()
    prior=importlib.import_module("verify-h212-contract")
    prior.main()
    folder=ROOT/"contracts/device/v1-expressions-long"
    revision=prior.revision(folder,["BASE.sha256","expression.schema.json","WIRE.md"])
    base=prior.revision(prior.EXTENSION,["BASE.sha256","expression.schema.json","WIRE.md"])
    assert (folder/"BASE.sha256").read_text().strip()==base
    assert revision in (ROOT/"firmware/device/DeviceWire.hpp").read_text()
    assert revision in (ROOT/"src/Companion.Host/Device/GatewaySettings.cs").read_text()
    schema=json.loads((folder/"expression.schema.json").read_text())
    prior.Draft202012Validator.check_schema(schema)
    props=schema["properties"]
    assert props["remainingMs"]=={"type":"integer","minimum":3011,"maximum":5000}
    assert props["command"]["properties"]["ttlMs"]["const"]==5000
    print("PASS H213 exact negotiated contract", revision)
    if args.contract_only:return
    with tempfile.TemporaryDirectory(prefix="companion-h213-native-") as tmp:
        for name in ("long_expression_test","studio_effects_test"):
            output=Path(tmp)/name
            subprocess.run(["g++","-std=c++17","-Wall","-Wextra","-Werror","-pedantic","-fsanitize=undefined","-fno-sanitize-recover=all",str(ROOT/"firmware/tests"/(name+".cpp")),"-o",str(output)],check=True)
            if name=="studio_effects_test":
                samples=Path(tmp)/"samples.txt"
                with samples.open("w") as file:subprocess.run([str(output)],stdout=file,check=True)
                subprocess.run(["node","--experimental-strip-types",str(ROOT/"firmware/tools/verify-studio-effects.mjs"),str(samples)],check=True)
            else:subprocess.run([str(output)],check=True)
if __name__=="__main__":main()
