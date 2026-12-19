"""Offline schema conformance. Requires Python jsonschema 4.18+ and referencing."""
from copy import deepcopy
import json
from pathlib import Path

from jsonschema import Draft202012Validator, FormatChecker
from referencing import Registry, Resource


ROOT = Path(__file__).resolve().parents[1] / "contracts"
DEVICE = ROOT / "device/v1"


def load(path):
    return json.loads(path.read_text(encoding="utf-8"))


def main():
    shared = ROOT / "v1/reaction-command.schema.json"
    schema = load(DEVICE / "display.schema.json")
    schema["$id"] = (DEVICE / "display.schema.json").as_uri()
    Draft202012Validator.check_schema(schema)
    registry = Registry().with_resource(shared.as_uri(), Resource.from_contents(load(shared)))
    validator = Draft202012Validator(schema, registry=registry, format_checker=FormatChecker())
    reaction, ack = load(DEVICE / "display.example.json")
    validator.validate(reaction)
    validator.validate(ack)
    if reaction["command"] != load(ROOT / "v1/examples/reaction-command.json"):
        raise ValueError("Host example drift")
    for result in ("expired", "duplicate", "rejected"):
        validator.validate(dict(ack, result=result))
    cases = load(DEVICE / "display.cases.json")
    for kind, field, value in cases:
        message = deepcopy({"reaction": reaction, "ack": ack}[kind])
        target = message
        *parents, key = field.split(".")
        for parent in parents:
            target = target[parent]
        target[key] = value
        if validator.is_valid(message):
            raise ValueError(f"Unexpected acceptance of {kind} {field}")
    print(f"PASS 5 valid messages and {len(cases)} invalid mutations")


if __name__ == "__main__":
    main()
