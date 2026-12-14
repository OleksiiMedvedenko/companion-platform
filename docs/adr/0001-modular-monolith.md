# ADR-0001: Local modular monolith

Status: Accepted for the initial increment (2026-12-13).

Context: The core handles long-lived I/O, typed rules, state and integrations; the physical device is unavailable. The source roadmap favors .NET and Python only for justified ML workloads.

Decision: Use .NET 10 LTS, Domain → no dependencies, Application → Domain, Host → Application, and tests. Single local process. Add Infrastructure when an actual persistence or external adapter is implemented. No generic repository, message broker, CQRS framework or microservices now. A concrete in-memory application service owns the first simulated state. Introduce focused repository ports with the v0.4 persistence use case, not an abstraction over nonexistent storage.

Consequences: Simple deployment and deterministic tests. State is volatile; no durable jobs. If a separate media worker is necessary after the voice spike, expose a narrow loopback contract. Review boundaries before physical integration.
