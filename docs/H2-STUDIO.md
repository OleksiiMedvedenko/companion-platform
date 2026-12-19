# H2.10 — Physical KoKo in Companion Studio

H2.9 remains installed VALID. Windows regression and actual Studio operator smoke passed on 2026-12-19. Do not run deployment/acceptance scripts. The new view is a local operator interface to the existing authenticated display gateway, not a simulator or a device firmware upgrade. See [ADR-0019](adr/0019-physical-studio-operator.md).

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

## First VALID cold-boot / Studio smoke

1. Power on the robot. Observe animated eyes and one short LCD tap/release while offline. No flash/reset command required. `--monitor` is optional, passive VALID telemetry only.
2. In one repository-root PowerShell, start `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-KoKoHost.ps1 -AiProvider fake`.
3. In a separate PowerShell, run `py -3.12 -B scripts/connect-koko.py --port COM3`; follow the two-second LCD hold/release grant. Existing private DPAPI Wi-Fi profile means no password input.
4. In another terminal run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-KoKoStudio.ps1`. Open **http://127.0.0.1:5173** and select **Physical KoKo**. The private file stays on the PC; no token entry in the browser.
5. Verify Robot connected / Disarmed. Click Arm display; wait for Armed. Click Greet once; watch physical expression and latest display ACK. Make two short taps (0.1–0.5 s), release and wait between; observe LCD count increase. No automatic expression on tap yet.
6. Click Stop robot output, verify Disarmed/Muted and neutral display. No timed gestural sequence or flash write. If result unknown, do not click repeatedly; check status. A two-second hold on physical LCD stops radio until next ordinary boot.

`Start-KoKoStudio.ps1` explicitly enables private operator bridge only in Vite development mode. Existing Live Simulation remains a separate view; global Host Stop/mute still applies to connected hardware. Expression Lab is preview-only. Switching view/hiding page cancels local requests, not a physical Stop. Ordinary Vite preview has no operator bridge. UI controls are not safe to publish to LAN.

Physical evidence: owner supplied actual H29 provision acceptance after opening the prior elevated PowerShell (ordinary session denied access to protected device.json; no ACL changes). UI screenshot showed Robot connected, Armed/Unmuted, 7 LCD taps, 154516 B heap, 8189892 B PSRAM, Applied ACK; subsequent screenshot showed 8 taps, Disarmed/Muted, Greet disabled. Owner reported success. Physical neutral is not independently visible in the screenshot; H29 local Stop/neutral passed yesterday. After full power removal, exact VALID telemetry remains unobserved by the new smoke; no new flash operations. Report issues, not secrets. Next: H2.11 route authenticated LCD taps through the Application behavior engine with admission/TTL/Stop; this increment deliberately does not simulate reactions or send new firmware commands.
