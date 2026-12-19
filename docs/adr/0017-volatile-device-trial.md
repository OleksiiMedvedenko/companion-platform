# ADR-0017: Locally authorized, recoverable H2 display trial

- Date: 2026-12-18
- Status: Proposed; deployment needs explicit review and approval
- Scope: H2.7, AC-002; no H3/H4

The H2.6a Windows target link and real isolated Host WSS loopback tests passed. Linked guard coverage reduces known storage paths; it is not proof of every low-level write path or runtime radio behavior. Keep the reviewed SDK and physical H1.2 RC intact until a fresh exact recovery snapshot and target trial link are reviewed.

Stage a separate trial that starts radio only after pending OTA and a physical LCD grant plus valid, fresh USB provision. Use private IP, dedicated gateway, full CA/hostname/date verification, RAM-only connection parameters and existing display/session contract. A local stop or 10-minute deadline closes output; no OTA validation. USB time is trusted from the owner PC within the specified uncertainty; reject invalid or expired clock ranges. Do not expose development/Ollama endpoints. No new behavior engine or physical actuator/media code.

Before any write, pin the trial application hash and capture the exact 16 MiB H1 state, including OTA1 and metadata, outside Git. If protected bytes differ, stop. A later expressly approved installer may write only OTA1 app sectors and candidate metadata sector, verify readback, boot once, and restore H1 from the captured bytes. Trial reset may fall back to factory OTA0; never assume that means H1 restored. Verify restoration and H1 boot. Do not permit a full-flash erase or security/calibration modification. Residual low-level paths and recovery are still subject to review; no deployment grant is implied by this ADR.
