# ADR-0002: Toolchain and provider boundaries

Status: Accepted for initial development; hardware SDK selection pending.

Decision: Target `net10.0`; SDK baseline 10.0.405 with `latestPatch` roll-forward within its feature band. Use central NuGet version management. React/TypeScript/Vite and Python are deferred until their slices. Use fake AI before external providers and keep local reactions independent of AI. Firmware language remains C++; do not conflate the Arduino BSP with the ESP-IDF firmware.

Consequences: Install a matching .NET SDK on the developer machine. The supplied sandbox has no .NET SDK or reachable installer; compilation and NuGet restore need independent verification. Direct dependency versions are fixed; generate and commit transitive lockfiles after the first successful restore, audit dependencies and pin CI actions to reviewed immutable SHAs before release. No external runtime dependencies in production projects.

Sources: [Support policy](https://dotnet.microsoft.com/en-us/platform/support/policy), [SDK downloads](https://dotnet.microsoft.com/en-us/download), [global.json](https://learn.microsoft.com/dotnet/core/tools/global-json), [xUnit v3](https://xunit.net/docs/getting-started/v3/getting-started).
