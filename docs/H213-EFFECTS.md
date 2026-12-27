# H2.13 Stable — visual quality

H2.12 was physically accepted as VALID with all pose ACKs and Stop paths, but manual inspection revealed missing animated decorations and a hard cut on normal expiration. This is a visual regression against the Studio renderer, not a radio/TLS failure.

H2.13 ports the original Studio pixel glyphs and timing: affection hearts, sadness tear growth/fall/ripple, anger mark, sleepy floating Z, surprise marks, thinking pulsing dots. Happy/affection/shy retain blush; neutral, curious, wink and skeptical use the Studio face contours. All twelve are compared against Studio, not invented from ACKs.

Manual auditions negotiate a separate exact hash and have up to 5000 ms from issue, conservatively shortened by heartbeat age. The freshness gate remains 2000 ms; final 400 ms blend contours and fade glyphs entirely inside the permitted lifetime. Explicit Stop, loss of session/lease, and generation change immediately clear output; no queues or replay. Existing H2.12/H2.9 negotiation and ordinary reactions remain bounded at 2 s. No changes to Wi-Fi credentials, TLS, flash guard, microphone, camera, or motors.

Historical candidate workflow: build and verify offline first. No USB/flash in source update. Deployment needs exact H212 recovery, reviewed image and sector plan, then owner approval. After installing, owner manually clicks all twelve poses in Physical Companion Studio, without a timed console exercise. Record actual observed appearance, smooth return, Stop and touch before accepting stable. An ACK alone is not visual evidence.

## Reviewed target build and next gate

Windows build and all 163 .NET / 70 Node tests plus real WSS pass. The new image extends OTA1 write extent by one sector to [0x510000,0x62f000); second metadata sector remains [0xe000,0xf000). Prepare-H213-ReadOnly.py --plan verifies exact local H212 VALID and H213 app/report. --snapshot requires explicit typed owner consent, reads 16 MiB without writes, and retains full H212 and the expanded recovery extent locally. Send only the hash receipt and folder name. A separately reviewed deployment step follows.

The PENDING runtime safeguard remains 600 s; it is not a console exercise. Owner checks poses at their own pace in Studio; no timed pose prompts, no automatic acceptance, no expiry bypass. If the trial expires or appearance is incorrect, leave USB connected and report; exact H212 recovery will remain available.

## Manual review runbook

After separately authorized Deploy-H213-Effects.py --install succeeds, launch Start-Companion.ps1 -AiProvider fake -Connect -Firmware H213 -Port COM3 in a separate console. Complete the physical pairing hold. In the first console run Deploy-H213-Effects.py --observe --port COM3 before clicking Arm display. The observer only reads telemetry and authenticated physical-status; it never sends commands. Select all 12 poses in any order in Studio, wait for the animations, inspect the LCD and smooth return. If satisfactory, tap LCD twice separately (actual reactions counted), click Stop robot output, and when observer confirms, hold LCD for 2 s and release. Send local h213-observation.json and an independent visual assessment. No per-pose timed prompts. A 600 s PENDING safety limit still applies. Any missing visual effect or failed evidence remains a failure; exact H212 recovery is available with separate consent. No acceptance mode in this package; do not reset PENDING.

## Accepted checkpoint and normal operation

All twelve expressions were applied visibly during manual Studio review; owner confirmed appearance and smooth return. Four LCD taps and applied reactions, both Stops and READY at 174473 ms. Exact accepted H213 full image SHA256: 0fc921f0eee299764f6a57627073a39111d691797f0dd94a57910dbfd91f90c9. The checkpoint installer requires local exact VALID readback and fresh monitor before recording acceptance. Finalization is case-specific, with the exact observation pinned even if the trial's ten-minute deadline has elapsed; it never reopens radio or extends trial runtime.

**Do not run the historical trial commands again.** Daily runbook: [WINDOWS-RUNBOOK](WINDOWS-RUNBOOK.md). New evidence on D: only. Existing C: backups are retained unchanged until verified migration and explicit cleanup approval. Prior recovery helpers which write under the user profile are historical; refactor storage before any future invocation. Current H213 firmware has no microphone, camera, head touch or servo command implementation. No general flash isolation claim.
