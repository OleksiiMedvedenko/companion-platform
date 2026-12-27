# A2 — Dialogue expressions

The Development Host can send a fresh completed dialogue's neutral or happy emotion to the existing physical expression slot. The default is off. In Physical Companion, connect and arm the display, then select Enable dialogue expressions. Open Live simulation and send a new chat message. Disable the mode in Physical Companion or use Stop to disarm. Stop and disconnect clear the permission. Switching views keeps the session active.

The Host captures permission before generation and checks the session, mode epoch, output generation and available display slot afterward. Busy output is dropped. Fallback, suppressed and invalid replies produce no expression. Existing TTL, ACK, authentication and Stop handling apply. No firmware changes, audio, motion or automatic arming are included.

Fake provider and isolated WSS checks cover the correlated expression and Stop. Physical dialogue acceptance and local Ollama multilingual and latency checks remain open. Restart the Host and Studio to load the new code before manual testing. Pair again if the device has rebooted. Select an explicit language or use Auto for UK, PL and EN.
