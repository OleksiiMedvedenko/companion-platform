# ADR-0004: Versioned, transport-independent events

Status: Accepted for the initial increment.

Decision: Separate the semantic event from its JSON representation. Version 1 simulation events use the baseline envelope with GUID IDs, UTC timestamps, correlation IDs and a typed payload. Source is restricted to `simulator` for the HTTP development route. Future authenticated hardware sources and WebSocket lifecycle use the same semantics, but require additional handshake/sequence/TTL/ACK contracts. Keep vendor-specific APIs behind adapters. Use server time for local cooldowns, never the caller's timestamp.

Consequences: The first slice is a local HTTP contract subset, not a device wire-protocol implementation. Replay deduplication is bounded, in memory and scoped to one process; durable and physical command semantics remain open. No external AI or device operations are performed.
