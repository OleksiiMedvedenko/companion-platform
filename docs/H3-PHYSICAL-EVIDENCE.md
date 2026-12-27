# H3 physical evidence

## Trial 3.1, display only, 2026-12-27 — ran clean

Variant `no-camera`, app SHA256 `4e415c3f…742c`, installed in OTA0 with owner approval.
It replaced factory 1.6.2; H2.13 in OTA1 was not written. All 16 MiB were read and
matched before and after the write. Private evidence: `KoKoBackup/h3-before-22zb9er4`,
`KoKoBackup/h3-trial-xphvuoey`, `KoKo-Temp/H3-trial-31.log`.

| Check | Result | Source |
|---|---|---|
| Long power press with USB connected | Turns the robot off | Owner |
| Face, all expressions, LCD taps, Stop | "Looks great", all steps done | Owner |
| Wi-Fi, TLS, session | 1 attempt, 1 session, 0 failures | Serial |
| Errors, guard denials, capability faults | 0 | Serial |
| Servo rail registers | Off before and after display start (`floating_low`) | Serial |
| LCD hold | Stopped, `review=READY` at 206 s | Serial |
| Internal heap connected | 151,680 free, 143,524 lowest, 106,484 largest block | Serial |
| Loop task stack | 2,316 bytes free at lowest | Serial |

**Accepted at 02:42 local time** with owner approval: only the 4 KB record was written, all
16 MiB matched, and H3 restarted as `ota=VALID` (`KoKoBackup/h3-trial-evj1wx_2`).

Not covered: camera, media link, head touch, sound, motors, a real crash or reset during
a trial, and the return to H2.13. The rail result is a register reading, not a voltage.

The first Host start failed because the gateway certificate had expired: it lasts 7 days.
The owner renewed the pairing; the new certificate ends 2027-01-03. Check the date before
each trial.

## Trial 3.2a, head touch, 2026-12-27 — passed

Installed H3 `no-camera`, no flash write. The owner approved the sensor setup writes.
Log: `KoKo-Temp/H3-trial-32a.log`.

| Check | Result | Source |
|---|---|---|
| Rail after a cold start on battery | Off, `capabilities=ALLOWED` | Serial |
| Sensor runs | 13, `fault_head=0`, no reconnect | Serial |
| Short touches | Zones 1, 3 and 2; 0.3, 0.3 and 0.6 s; smile each time | Owner |
| Long touch | Zone 1, 2.1 s; affection face with hearts | Owner |
| No touch | 30 s without a false event | Owner, serial |
| Rail during the test | Off in all 127 reports | Serial |
| Memory, loop stack | 143,528 lowest; 2,316 bytes free at lowest | Serial |

Open: which zone is the front, middle and back. The owner's list has no positions, and in
the order asked it would give 1, 3, 2, which is not a line. Do not use zones for behavior
before one labeled check. The 0.7 s limit between a tap and petting fits these values.
