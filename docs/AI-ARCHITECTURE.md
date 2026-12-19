# Local-first intelligence — planned extension

**Checkpoint note (2026-12-16):** A1 opt-in Ollama is now implemented and owner-verified; fake remains the default. See [A1-LOCAL-AI](A1-LOCAL-AI.md) and [STATUS](STATUS.md). The architecture/backlog below is the original I-006 planning record, not evidence that broader AI routing exists.


Status: planned, documentation only (2026-12-14). This extends AC-022/023 in v0.3 and AC-040/045 in v0.5; it does not change the modular monolith, release gates, or the current fake-provider implementation.

## Development hardware profile

| Component | Owner-reported baseline |
|---|---|
| GPU | NVIDIA GeForce RTX 4070, 12 GB VRAM |
| Memory | 32 GB RAM |
| CPU | Intel Core i7, 14th generation; exact SKU pending |
| OS | Windows (development logs); edition/build pending |
| Device | M5Stack StackChan K151; not yet received |

Verify the exact CPU, installed RAM, GPU/driver, free VRAM, OS and audio/network devices before benchmark runs. The 12 GB rating is total VRAM, not an available inference budget. Driver, game, desktop, STT/TTS and KV-cache allocations compete for resources. [Ollama hardware support](https://docs.ollama.com/gpu) lists RTX 4070; this is compatibility documentation, not measured performance on this PC.

## Target topology

```text
StackChan K151 (sensors / physical output)
             | authenticated LAN device adapter (v0.2)
Companion.Host / Application (.NET)
  context, persona, language, memory, permission checks
             | sanitized request / cancellation
         AI Router ---- Resource Manager (CPU/RAM/GPU/VRAM)
             |             | capacity and gaming policy
             |             + Model Manager (owned model lifecycle)
             + local Ollama HTTP (default candidate)
             + cloud Claude API (explicit opt-in)
             + deterministic local fallback
             |
  validated reply -> action arbiter -> speech / face / device
```

Keep the current IAiProvider boundary; add orchestration and infrastructure adapters only at the relevant milestone. The router selects a provider; it does not grant permissions. No model gets direct authority over memory, tools, resources, or motors. No credentials in Studio or prompts. No microservices required by this design.

## Planned backlog

| ID | Addition | Purpose / exit criteria | Milestone |
|---|---|---|---|
| AI-001 | Hardware Profile | Capture measured hardware and runtime availability; report unknown values as unknown. | AC-022, v0.3 |
| AI-002 | AI Router | LocalOnly (default), Auto (eligible local first, cloud only with explicit request/consent) and CloudOnly (explicit opt-in); manual override never overrides privacy or safety. Record selection reason and provider errors. | AC-022/023, v0.3 |
| AI-003 | Resource Manager | Read CPU, RAM, GPU utilization and total/free VRAM; enforce bounded admission, concurrency and measured headroom; defer AI when games need capacity. Use OS/NVIDIA telemetry as well as model residency data. | AC-022 baseline, AC-040/045 v0.5 gaming policy |
| AI-004 | Model Manager | List installed/running models, version/digest, context and residency; explicit approval for downloads; bounded preload/unload of models owned by the platform; avoid disrupting other clients. | AC-022, v0.3 |
| AI-005 | AI Benchmark | Compare quality, multilingual accuracy, cold/warm latency, token rate, peak VRAM/RAM, cancellation and gaming overhead using fixed non-private fixtures. | AC-022/023, v0.3; AC-042, v0.5 |
| AI-006 | Fallback Policy | Handle offline, timeout, invalid reply, overloaded GPU, model unavailable, exhausted budget and denied cloud consent. Remain responsive with deterministic local reactions, a localized unavailable response or no action. No unapproved provider escalation. | AC-022/023, v0.3 |
| AI-007 | Intelligence Center | Companion Studio page: mode, model, capabilities, usage, health, resource state, manual download controls and clear routing reasons. No API keys in browser. | AC-045, v0.5; optional minimal settings in v0.3 |
| AI-008 | Privacy Policy | Deny private data transfer by default; authorize and filter context before provider selection and again before dispatch; no silent cloud fallback. Test guest/shared isolation, logs and rejected requests. | AC-022/023, v0.3; AC-033/034, v0.4 |

## Ollama evaluation boundary

Use the existing HTTP interface rather than reimplementing model loading. Candidate endpoints: [running models](https://docs.ollama.com/api/ps) (`GET /api/ps`, `size_vram`, digest, context), [pull](https://docs.ollama.com/api/pull) (`POST /api/pull`), [generate](https://docs.ollama.com/api/generate) and [chat](https://docs.ollama.com/api/chat) (`keep_alive`, structured output and streaming), [installed models](https://docs.ollama.com/api/tags). A zero keep-alive requests immediate unload; verify actual residency with `ps`. Do not assume Ollama reports total system/free GPU memory or owns every loaded model. Bind to loopback; explicitly disable cloud features or verify local-only configuration before any private workloads. Check the actual version, license and model terms at adoption. Download only after disk/bandwidth approval.

Start with a small quantized multilingual instruct candidate (roughly 4–8B class), a conservative context such as 4k, one in-flight generation and measured headroom. This is a starting hypothesis, not a model selection or performance guarantee. Do not select solely by parameter count. Larger/context-heavy models, concurrent STT/vision and game use must pass capacity tests before admission. Recheck model catalogs and license before choosing named models.

## Benchmark protocol

Compare at least two local candidates and, only if approved, a cloud baseline. Use 10–20 matched prompts per locale (UK/PL/EN), including humor, explicit language switches, short/mixed inputs, truthful status and structured emotion replies. Record exact model digest, quantization, context, seed/settings, driver, runtime, warm/cold state, p50/p95 first-token and end-to-end latency, tokens/s, peak memory, power/load where available, answer quality and language rating, invalid output and cancellation rates. Compare game FPS/1% lows at idle, during inference and after unload; roadmap overhead target <5% against a measured baseline, not a promise. No private prompts or paid benchmark without explicit approval.

## Routing and fallback constraints

1. Apply stop/mute and access policies first. Choose only eligible providers and minimized context.
2. Local capacity unavailable: defer, use a small approved local model if it fits, or return a deterministic localized response. Never silently send private data to cloud.
3. Cloud permitted: check explicit consent, internet, budget, deadlines and circuit state; otherwise use the local fallback. No automatic purchases or remote calls from background jobs without permission.
4. Model errors/invalid schema: bounded retry only where safe; never replay tool actions or late speech. Preserve cancellation and correlation IDs. Log redacted decision reasons, not private content.
5. Gaming profile: suspend proactive generations, release platform-owned models when safe, leave touch/display reflexes available; use measured hysteresis to avoid repeated load/unload. Resume inference only after capacity recovery.

No Ollama installation, model download, cloud provider, new dependency or resource manager implementation is included in I-005.4. Revisit at v0.3 after the v0.1 and hardware gates.
