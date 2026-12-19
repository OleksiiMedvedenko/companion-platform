"""H2.1b candidate schema/trace verification; optional developer jsonschema 4.26.0."""
from copy import deepcopy
import hashlib
import json
from pathlib import Path

from jsonschema import Draft202012Validator, FormatChecker
from jsonschema.exceptions import ValidationError
from referencing import Registry, Resource

ROOT = Path(__file__).resolve().parents[1]
CONTRACT = ROOT / "contracts/device/v1"


def load(name):
    return json.loads((CONTRACT / name).read_text(encoding="utf-8"))


def revision():
    expected, *entries = (CONTRACT / "REVISION.sha256").read_text(encoding="ascii").splitlines()
    names = ["display.schema.json", "message.schema.json", "WIRE.md", "../../v1/reaction-command.schema.json"]
    actual = [f"{hashlib.sha256((CONTRACT / name).read_bytes()).hexdigest()}  {name}" for name in names]
    if entries != actual or hashlib.sha256(("\n".join(actual) + "\n").encode("ascii")).hexdigest() != expected:
        raise ValueError("Candidate revision drift")
    return expected


def validator():
    paths = [CONTRACT / "message.schema.json", CONTRACT / "display.schema.json",
             ROOT / "contracts/v1/reaction-command.schema.json"]
    schemas = []
    for path in paths:
        schema = json.loads(path.read_text(encoding="utf-8"))
        schema["$id"] = path.resolve().as_uri()
        Draft202012Validator.check_schema(schema)
        schemas.append(schema)
    registry = Registry().with_resources((s["$id"], Resource.from_contents(s)) for s in schemas)
    return Draft202012Validator(schemas[0], registry=registry, format_checker=FormatChecker())


def strict_json(raw, check):
    def pairs(items):
        out = {}
        for key, value in items:
            if key in out:
                raise ValueError("Duplicate property")
            out[key] = value
        return out

    def invalid_number(_):
        raise ValueError("Noncanonical numeric token")

    if not isinstance(raw, str) or not 1 <= len(raw.encode("utf-8")) <= 4096:
        raise ValueError("Text/size")
    value = json.loads(raw, object_pairs_hook=pairs, parse_float=invalid_number, parse_constant=invalid_number,
                       parse_int=lambda s: int(s) if s.isascii() and s.isdigit() else invalid_number(s))
    def depth(item, level=0):
        if level > 12:
            raise ValueError("Depth")
        if isinstance(item, dict):
            for child in item.values():
                depth(child, level + 1)
        elif isinstance(item, list):
            for child in item:
                depth(child, level + 1)
    depth(value)
    check.validate(value)
    return value


def main():
    check = validator()
    trace = load("session.example.json")
    for frame in trace:
        strict_json(json.dumps(frame), check)
    expected = revision()
    if trace[0]["contractHash"] != expected or trace[1]["contractHash"] != expected:
        raise ValueError("Hello/welcome hash mismatch")
    for index, field, value in load("session.cases.json"):
        frame = deepcopy(trace[index])
        frame[field] = value
        if check.is_valid(frame):
            raise ValueError(f"Accepted invalid: {index}/{field}")
    for raw in ['{"v":1,"v":1}', '{"v":1e0}', '{"v":NaN}', 'a'*4097, '[]', b'{}']:
        try:
            strict_json(raw, check)
        except (ValueError, TypeError, ValidationError, RecursionError):
            continue
        raise ValueError("Accepted invalid encoding")
    print(f"PASS candidate revision, {len(trace)} valid frames, {len(load('session.cases.json'))} schema negatives and 6 encoding negatives")


if __name__ == "__main__":
    main()
