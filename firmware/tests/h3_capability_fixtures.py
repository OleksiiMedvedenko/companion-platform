"""Generate h3_capability_fixtures.hpp from contracts/device/v2-capabilities.

--check fails when the header no longer matches the contract. Scenario results
come from the contract model run with the stage 2 capability set, so a scenario
that uses audio expects `unsupported` here.
"""
from copy import deepcopy
import importlib
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
model = importlib.import_module("verify-h3-contract")
HEADER = Path(__file__).with_name("h3_capability_fixtures.hpp")
COMPILED = ["headTouch", "camera", "motion", "idleMotion"]
REQUESTS = ["grant", "recover", "nod", "shake", "turn", "center", "capture", "view", "play", "listen", "revoke", "release"]
OPS = ["heartbeat", "tick", "touch", "lcdTouch", "mediaOpen", "mediaLost", "mediaDone", "cameraReady", "cameraStopped", "moveDone",
       "fault", "disconnect", "connect", "reboot", "arm", "stop", "mute", *REQUESTS]
FIELDS = {"at", "local", "send", "expect", "repeat", "indicator", "capability", "id", "grant", "target", "duration", "set",
          "generation", "bytes"}


def text(frame):
    return json.dumps(frame, separators=(",", ":"))


def mutation(before, after):
    start = 0
    while start < min(len(before), len(after)) and before[start] == after[start]:
        start += 1
    tail = 0
    while tail < min(len(before), len(after)) - start and before[-1 - tail] == after[-1 - tail]:
        tail += 1
    return start, len(before) - start - tail, after[start:len(after) - tail]


def replay(scenario, frames):
    """Run the contract model without audio. Yields one row per step."""
    device = model.Device(COMPILED)
    labels, generation, revision, spare = {}, 0, 0, 1000

    def number(name):
        return labels.setdefault(name, len(labels) + 1)

    for step in scenario["steps"]:
        event, capability = step.get("local"), step.get("capability")
        media = "camera" in device.grants
        absent = event == "audio" or event == "moveDone" and "motion" not in device.ops or event in ("mediaOpen", "mediaLost") and not media or \
            event == "mediaDone" and "camera" not in device.ops or event == "fault" and capability not in COMPILED or \
            event in ("cameraReady", "cameraStopped") and not device.camera_on
        if set(step) - FIELDS:
            raise ValueError(f"Unknown step field in {scenario['name']}")
        if absent:
            continue
        row = dict(at=step["at"], op=event or step["send"], repeat=step.get("repeat", 1), cap=capability or "camera",
                   id=0, ref=0, seq=0, anchor=0, remaining=2000, value=0, generation=0, foreign=0)
        results = set()
        for n in range(row["repeat"]):
            at = step["at"] + n
            try:
                if event:
                    if event == "connect":
                        revision = 0
                    out = device.local(event, at, capability)
                else:
                    send = step["send"]
                    control = send in ("arm", "stop", "mute")
                    frame = deepcopy(frames["control" if control else send])
                    body = frame.get("command", frame)
                    frame.update(sessionId=device.session, seq=device.incoming + 1)
                    if control:
                        generation = step.get("generation", generation + (send == "stop"))
                        revision += 1
                        frame.update(controlRevision=revision, outputGeneration=generation, armed=send != "stop",
                                     stopped=send == "stop", muted=send != "arm")
                    else:
                        if "id" in step:
                            row["id"] = number(step["id"])
                        elif n == 0:
                            row["id"], spare = spare, spare + row["repeat"]
                        row["ref"] = number(step.get("grant", step.get("target", "none")))
                        body.update(id=str(row["id"] + n), correlationId="c")
                        body["targetId" if send == "release" else "grantId"] = str(row["ref"])
                        if capability:
                            body["capability"] = capability
                        row["cap"] = body.get("capability", "camera")
                        if "command" in frame:
                            frame["anchorSeq"], body["outputGeneration"] = device.anchor or 1, generation
                        if "duration" in step:
                            body["durationMs"] = step["duration"]
                        for field in ("durationMs", "totalBytes", "maxMs"):
                            row["value"] = body.get(field, row["value"])
                    for path, value in step.get("set", {}).items():
                        model.assign(frame, path, value)
                        if path == "sessionId":
                            row["foreign"] = 1
                        elif path in ("seq", "anchorSeq", "remainingMs"):
                            row[{"anchorSeq": "anchor", "remainingMs": "remaining"}.get(path, path)] = value
                        elif path in ("command.totalBytes", "command.maxMs"):
                            row["value"] = value
                        elif path != "command.outputGeneration":
                            raise ValueError(f"Unsupported override {path}")
                    row["generation"] = body.get("outputGeneration", generation)
                    out = device.receive(frame, at)
                results.add(" ".join(model.brief(frame) for frame in out))
            except model.Closed:
                results.add("closed")
        if len(results) != 1:
            raise ValueError(f"Repeated step differs in {scenario['name']}")
        row.update(indicator=int(device.indicator), expect=results.pop())
        yield row


def render():
    frames, cases, scenarios = model.load("frames.json"), model.load("cases.json"), model.load("scenarios.json")
    revision = model.candidate_revision(False)
    for frame in frames.values():
        if "contractHash" in frame:
            frame["contractHash"] = revision
    names = list(frames)
    lines = ["// Generated by h3_capability_fixtures.py. Do not edit.", "#pragma once", "#include <cstdint>", "",
             "namespace fixture {", f'inline constexpr char revision[] = "{revision}";',
             "struct Frame { const char* name; const char* json; };", "inline constexpr Frame frames[] = {"]
    lines += [f'    {{"{name}", R"j({text(frame)})j"}},' for name, frame in frames.items()]
    lines += ["};", "// Replace `remove` bytes of frames[frame] at `at` with `insert`. Every result must be refused.",
              "struct Mutation { std::uint8_t frame; std::uint16_t at, remove; const char* insert; };",
              "inline constexpr Mutation mutations[] = {"]
    for name, path, value in cases["invalid"] + [case for case in cases["mediaBinding"] if case[0] == "mediaWelcome"]:
        if name not in REQUESTS + ["control", "mediaWelcome", "scene", "sceneQuiet"]:
            continue
        broken = deepcopy(frames[name])
        model.assign(broken, path, value)
        at, remove, insert = mutation(text(frames[name]), text(broken))
        lines.append(f'    {{{names.index(name)}, {at}, {remove}, R"j({insert})j"}}, // {path}')
    lines += ["};", "struct Media { const char* header; std::uint32_t length, index, received, total; bool last; };",
              "inline constexpr Media media[] = {"]
    lines += [f'    {{"{header}", {length}, {index}, {received}, {total}, {str(result == "final").lower()}}},'
              for _, header, length, capability, index, received, total, result in cases["media"]
              if capability == "camera" and result in ("ok", "final")]
    lines += ["};", "enum class Op : std::uint8_t { " + ", ".join(OPS) + " };",
              "enum Cap : std::uint8_t { " + ", ".join(model.ORDER) + " };",
              "// id and ref are labels. seq and anchor are 0 unless the scenario overrides them.",
              "struct Step { std::uint32_t at; Op op; std::uint16_t repeat; Cap cap; std::uint16_t id, ref; std::uint32_t seq, anchor, "
              "remaining, value; std::uint8_t generation; bool foreign, indicator; const char* expect; };",
              "inline constexpr Step steps[] = {"]
    index, count = [], 0
    for scenario in scenarios:
        rows = list(replay(scenario, frames))
        index.append(f'    {{"{scenario["name"]}", {count}, {len(rows)}}},')
        count += len(rows)
        lines.append(f"    // {scenario['name']}")
        lines += ["    {{{at}, Op::{op}, {repeat}, {cap}, {id}, {ref}, {seq}, {anchor}, {remaining}, {value}, {generation}, "
                  "{foreign}, {indicator}, \"{expect}\"}},".format(**dict(row, foreign=str(bool(row["foreign"])).lower(),
                                                                          indicator=str(bool(row["indicator"])).lower()))
                  for row in rows]
    lines += ["};", "struct Scenario { const char* name; std::uint16_t first, count; };", "inline constexpr Scenario scenarios[] = {",
              *index, "};", "}"]
    return "\n".join(lines) + "\n", len(scenarios), count


def main():
    content, scenarios, steps = render()
    if "--check" in sys.argv[1:]:
        if not HEADER.is_file() or HEADER.read_text(encoding="utf-8") != content:
            raise SystemExit("STOP: fixture header drift, review and regenerate")
    else:
        HEADER.write_text(content, encoding="utf-8", newline="\n")
    print(f"PASS capability fixtures: {scenarios} scenarios, {steps} steps")


if __name__ == "__main__":
    main()
