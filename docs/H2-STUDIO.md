# H2.10–H2.11 — Physical Companion in Companion Studio

Since 2026-12-27 the controls of this view are on the pages Companion, Emotions and Settings, see [STUDIO-HUB](STUDIO-HUB.md).

H2.9 remains installed VALID. Windows regression and actual Studio operator smoke passed on 2026-12-19. Do not run deployment/acceptance scripts. The new view is a local operator interface to the existing authenticated display gateway, not a simulator or a device firmware upgrade. See [ADR-0019](adr/0019-physical-studio-operator.md).

## H2.12b: expression audition candidate

After the H2.12b source update, Physical Companion shows twelve named pose controls and a separate correlated expression receipt. H29 still supports only Arm/Greet/LCD reactions/Stop; expression buttons are disabled until an exact H212 revision is negotiated. No USB or firmware write in this source-only update. See [H2.12](history/H2-EXPRESSIONS.md) for gates and local regression.

## H2.11: one console and LCD behavior

H2.10 has passed the owner smoke. H2.11 source regression and owner physical LCD behavior/Stop smoke passed on 2026-12-19; leave H2.9 installed. Launcher shutdown has not yet been independently confirmed. Stop existing Host and Studio before applying the source patch. The new one-console launcher shares the existing scoped configuration and starts both processes:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-Companion.ps1 -AiProvider fake
```

Open http://127.0.0.1:5173 → Physical Companion. For the already provisioned robot, leave it powered; its existing firmware reconnects after Host restarts. Wait for Connected / Disarmed, then Arm. One short tap/release should display a smile (the Greeting command); the LCD tap counter and applied LCD reaction counter can be checked separately. Wait about 3 s between ordinary taps. Two rapid taps should not trigger queued output. Press Stop; a short tap may still increase the diagnostic count, but must not increase the applied reaction counter. Ctrl+C in the launcher should terminate both owned processes. If either remains, report rather than starting duplicate listeners. Existing standalone launch scripts remain available for independent diagnosis.

After an ordinary cold boot only, invoke the launcher with `-Connect -Port COM3` to provision via the existing Wi-Fi profile and follow the physical LCD hold/release prompt. Do not use this flag for an already provisioned connected device. The launcher checks its own listeners before USB pairing. Same-user elevated PowerShell may be required by the existing private file ACL. No networking, firmware or ACL changes.

Greet uses the existing 30-second greeting cooldown. A short physical LCD tap has a shared two-second touch cooldown; rapid and disarmed taps may still increase the diagnostic count. The current display slot and heartbeat/ACK/Stop rules can also suppress output. Owner reported visible physical reactions and Stop, with screenshots showing 4 taps / 3 applied reactions while armed and later 24 taps / 13 applied reactions while disarmed/muted. The distinction between total and applied counts is expected. Exact gesture intervals were not measured. USB carries volatile bootstrap, not ongoing WSS traffic. USB data may be disconnected only if power is maintained independently; after power loss, the existing explicit USB provisioning step is required. No USB-free power-cycle or unattended pairing was demonstrated.

All other physical expressions require a separately reviewed wire/firmware increment; Expression Lab remains local preview only. See [ADR-0020](adr/0020-authenticated-lcd-reactions.md).

## Verify source on Windows

From the repository root, with the existing backend and Studio stopped:

```powershell
py -3.12 -B scripts/verify-h2-gateway.py
Set-Location src/Companion.Web
npm.cmd test
npm.cmd run lint
npm.cmd run build
```

The gateway probe uses ephemeral loopback sockets and an ephemeral certificate; no device access or flash. Node middleware tests also use synthetic credentials and loopback requests only. Use existing package-lock dependencies; no dependency upgrades.

## Historical H2.10 first VALID cold-boot / operator smoke

1. Power on the robot. Observe animated eyes and one short LCD tap/release while offline. No flash/reset command required. `--monitor` is optional, passive VALID telemetry only.
2. In one repository-root PowerShell, start `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-CompanionHost.ps1 -AiProvider fake`.
3. In a separate PowerShell, run `py -3.12 -B scripts/connect-companion.py --port COM3`; follow the two-second LCD hold/release grant. Existing private DPAPI Wi-Fi profile means no password input.
4. In another terminal run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-CompanionStudio.ps1`. Open **http://127.0.0.1:5173** and select **Physical Companion**. The private file stays on the PC; no token entry in the browser.
5. For H2.10 only: verify Robot connected / Disarmed. Click Arm display; wait for Armed. Click Greet once; watch physical expression and latest display ACK. Make two short taps (0.1–0.5 s), release and wait between; observe LCD count increase. No automatic expression on tap yet.
6. Click Stop robot output, verify Disarmed/Muted and neutral display. No timed gestural sequence or flash write. If result unknown, do not click repeatedly; check status. A two-second hold on physical LCD stops radio until next ordinary boot.

`Start-CompanionStudio.ps1` explicitly enables private operator bridge only in Vite development mode. Existing Live Simulation remains a separate view; global Host Stop/mute still applies to connected hardware. Expression Lab is preview-only. Switching view/hiding page cancels local requests, not a physical Stop. Ordinary Vite preview has no operator bridge. UI controls are not safe to publish to LAN.

Physical evidence: owner supplied actual H29 provision acceptance after opening the prior elevated PowerShell (ordinary session denied access to protected device.json; no ACL changes). UI screenshot showed Robot connected, Armed/Unmuted, 7 LCD taps, 154516 B heap, 8189892 B PSRAM, Applied ACK; subsequent screenshot showed 8 taps, Disarmed/Muted, Greet disabled. Owner reported success. Physical neutral is not independently visible in the screenshot; H29 local Stop/neutral passed yesterday. After full power removal, exact VALID telemetry remains unobserved by the new smoke; no new flash operations. Report issues, not secrets. H2.10 did not generate automatic LCD reactions. H2.11 adds host-side routing, confirmed by the evidence above.
