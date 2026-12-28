# Companion Platform

A small desktop robot that lives by itself and talks: a local-first companion for the M5Stack StackChan K151, in Ukrainian, Polish and English.
The robot looks around, reacts to touch and falls asleep without the PC. With the PC it shows emotions, moves its mouth with the voice, takes single
photos and is controlled from Companion Studio in the browser. Nothing goes to a cloud.

What works now and what is open: [status](docs/STATUS.md). What comes next: [plan](docs/HARDWARE-FOUNDATION-PLAN.md).

## Start

In an elevated PowerShell, with the robot:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-CompanionAll.ps1
```

Without the robot, with a simulator:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-CompanionSimulator.ps1
```

Open http://127.0.0.1:5173. Ctrl+C in the same window stops everything. Options, pairing and problems: [runbook](docs/WINDOWS-RUNBOOK.md).

## Development

Needed: Windows, the .NET 10 SDK of `global.json`, Node.js 24, Python 3.12. The firmware needs its own [toolchain](firmware/README.md).

```powershell
dotnet test Companion.slnx -c Debug
py -3.12 -m unittest discover -s firmware/tests -p "test_*.py"
py -3.12 scripts/run-native-tests.py
py -3.12 scripts/check-doc-links.py
cd src/Companion.Web; npm ci; npm run typecheck; npm run lint; npm test; npm run build
```

The full sequence with the browser check is in the [quality gate](docs/QUALITY-GATE.md).

| Folder | Content |
|---|---|
| `src/Companion.Domain`, `src/Companion.Application` | State, rules, use cases |
| `src/Companion.Host` | Local API, conversation, voices, the gateway of the robot |
| `src/Companion.Web` | Companion Studio, React |
| `firmware` | Robot, C++ for ESP32-S3, with native tests |
| `contracts` | Messages between the PC, the robot and the simulator |
| `tests`, `scripts` | .NET tests, simulator, start and check scripts |
| `docs` | [Index of all documents](docs/README.md) |

## Safety

- The development API and Ollama answer only on this PC. Only the paired robot connects over the network, with TLS and its own certificate.
- Writing firmware, motors and the camera have their own rules and approvals: [safety baseline](docs/H3-H4-SAFETY-BASELINE.md).
- Keys, photos, private logs and flash backups never enter the repository.

Working rules: [AGENTS.md](AGENTS.md).
