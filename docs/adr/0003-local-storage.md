# ADR-0003: Local persistence when required

Status: Accepted direction. The first store is in [ADR-0030](0030-local-memory.md), without EF Core.

Decision: Keep v0.1 state in memory; introduce EF Core/SQLite with explicit use-case repository interfaces, migrations, backup and profile-scoped retrieval in v0.4. No database or cloud credentials in the foundation. Persistent data will live in per-user app-data outside Git.

Consequences: Restart resets the initial simulation. Do not present volatile state as memory. Revisit database selection only with evidence of a multi-client/server requirement.
