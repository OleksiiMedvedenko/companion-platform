# H3 trial sequence (task 2.10a, 2026-12-26)

Offline analysis. It authorizes no flash. The owner accepted the recommended slot on
2026-12-27. Writing it to the robot needs a separate approval of the exact artifact,
which must say again that factory firmware is replaced.

## Problem

The earlier plan writes H3 over H2.13 in OTA1. If the trial resets before acceptance,
the bootloader selects OTA0: factory 1.6.2, which powers the servo rail (finding B4).

## Recommendation: put H3 in OTA0 and leave H2.13 untouched

Write order: H3 app into OTA0, then the first metadata sector (0xD000) with
sequence 3, NEW. The bootloader turns NEW into PENDING at the first start and into
ABORTED at the next reset. OTA1 and the second sector are never written.

| Moment | Earlier plan, H3 in OTA1 | Recommended, H3 in OTA0 |
|---|---|---|
| App write interrupted | factory | H2.13 |
| Metadata sector erased or torn | factory | H2.13 |
| Trial resets or crashes | factory | H2.13 |
| Return to H2.13 | rewrite app and metadata | rewrite one 4 KB sector |

Evidence: `boots()` from `H3ReturnPlan.py`, run on the saved H2.13 VALID image and the
current H3 app, with the app write cut at every 64 KB. This is a model of the ESP-IDF
bootloader, not a device test.

After a failed trial H2.13 starts but stays **dark**: its metadata check accepts only
sequences 1 and 2, so it stops before display init. That state does not touch the servo
rail. Restoring the first sector to sequence 1, VALID brings the face back.

Cost: factory 1.6.2 is removed from the robot. Its slot is byte-identical in the
pre-KoKo backup on C: and the recovery copy on D:. NVS, with the servo zero positions,
and assets are not written. A full 16 MiB restore has never been tested.

Rejected: H2.13 copied into both slots (more writes, same dark fallback) and H3 marked
VALID at once (a crash would loop in H3 with no fallback).

## Work it needs

- Done (2.10a2): `SlotReview` starts H3 only from OTA0 with sequence 3 and OTA1 VALID as
  fallback. H2.13 sources are unchanged.
- Done (2.10b): `Prepare-H3-ReadOnly.py`, offline plan and a locked read-only snapshot.
- Done (2.10c): `Run-H3-Trial.py --install | --accept | --restore`. It writes only OTA0 and
  0xD000. Restore writes the first sector; factory firmware returns with `--factory`, or by
  itself when the OTA0 slot is incomplete. The record is restored before the slot, so
  factory firmware is never selected. Device modes are locked in code until 2.11.
- `Restore-H213-From-H3.py` covers only the earlier OTA1 layout and stops on this one.

## Owner answers and what they change

| Question | Answer | Effect |
|---|---|---|
| USB port, runs unplugged | Runs from the charged battery; port not named | Unplugging USB is not a stop. Use the base port: M5Stack recommends it because of head movement |
| Long power press | Full power off | It is the emergency stop. Not stated by M5Stack for a connected USB cable, so it is tested first in the runbook |
| Button reachable | Yes, from the side and from below | Hands stay away from the head |
| Multimeter or USB meter | None | Rail voltage cannot be measured. The first trial relies on register reads and never powers the rail. The owner will not buy a meter, see below |

## Motors without a meter (stage 4)

Without a meter nobody can prove 0 V on the servo rail. Indirect signs only: the PY32
register, the INA226 battery current, the servo voltage register once the rail is on,
and a head that does not hold, buzz or warm up. Stage 4 must therefore treat the rail as
possibly live at all times: hands clear, and full power-off by the button as the stop.
A safe order is proposed before stage 4.

Every trial starts from a full power-off, so an earlier firmware cannot leave the rail on.

Sources: [StackChan](https://docs.m5stack.com/en/StackChan),
[CoreS3](https://docs.m5stack.com/en/core/CoreS3),
[ESP-IDF OTA](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/system/ota.html).
