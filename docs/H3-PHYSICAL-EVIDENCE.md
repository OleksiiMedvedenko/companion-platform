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
