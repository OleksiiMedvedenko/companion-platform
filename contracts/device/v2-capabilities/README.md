# Device capabilities | CANDIDATE

**Not frozen. Not approved for a device.** Stage 2 implements head touch and camera from it, under H3 / AC-010–015 and H4 / AC-021/024. The robot build after it adds named moves, the scene and the state report. `REVISION.sha256` is a candidate for PC tests and changes with every edit. Run the verifier with `--write-revision` after an edit and update both codecs. Decision record: [ADR-0027](../../../docs/adr/0027-device-capability-contract.md).

| File | Content |
|---|---|
| [WIRE.md](WIRE.md) | Rules |
| `message.schema.json` | Control connection. References the unchanged v1 and expression schemas |
| `media.schema.json` | Text frames of the media connection |
| `BASE.sha256` | Extended revision, H2.13 |
| `frames.json` | One valid example per frame |
| `cases.json` | `invalid`: frame, path, value. `helloOrder`: valid shape, wrong order. `mediaBinding`: field that must not differ from `media.hello`. `media`: name, header hex, payload length, capability, expected index, bytes received, total, result. `streams`: ordered chunks, ends and End messages on one media connection |
| `scenarios.json` | Stateful device cases |

In `scenarios.json`, `at` is device time in ms. `send` is a gateway frame from `frames.json` or a control shorthand (`arm`, `stop`, `mute`). `local` is a device-side stimulus. The runner fills session, sequence, anchor and generation. `id`, `grant` and `target` are labels turned into UUIDs. `set` overrides a field. `repeat` runs a step again each ms. `indicator` is the expected capture indicator. `expect` lists device output in order. Future firmware and Host codecs should replay the same cases.

Run `py -3.12 -B scripts/verify-h3-contract.py`. It checks the schemas, all cases and a small deterministic model. It also removes each stateful rule in turn and requires a scenario to fail. Schema checks need jsonschema 4.26.0. Without it they are reported as not run and the exit code is 2. The Host part (grant origin, timeouts, uncertainty) is a separate design model. No model here is firmware, Host or hardware evidence.

Before freeze: owner decisions in ADR-0027, the listed measurements, both codecs passing the shared cases, then the final `REVISION.sha256`.
