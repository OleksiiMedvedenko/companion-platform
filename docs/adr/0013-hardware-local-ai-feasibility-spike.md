# ADR-0013 — Narrow hardware and local AI feasibility spike

Date: 2026-12-16 | Status: Accepted for spike scope; acceptance pending | Scope: A1, H2, A2 within AC-010–015 and AC-022/023

## Context

Owner approved the hardware feasibility plan and a narrow local AI slice before the normal milestone order. The supplied archive identifies the verified snapshot below. I-006 is still in release review. The previous Windows evidence is historical: 117 backend tests, 50 web tests, 25 browser/Production checks. Integration CI remains open. The factory device experience is owner-reported, not a verified defect diagnosis.

Verified archive commit: `2cab9d1b5d3d21e1e7cc570c3374ebdb68879b9c`; SHA-256 `2d8c45b6ddb52a4b1c201f575ff1d8de78d8f5a6cfda2d3431f3ac00098ec3c9`.

## Decision

- Preserve the roadmap and open foundation gate. A1 first: opt-in local text provider through the existing IAiProvider port; fake remains default. No model download, cloud, history, tools, device output or new dependency. Use Ollama HTTP API with independently validated schema, one current turn, bounded response and cancellation. The model allowlist is intentionally limited to qwen3:8b and qwen3:4b for this spike; local runtime cloud disabling must be verified by the owner.
- H2 only after A1 review and protocol agreement with firmware: authenticated WSS on a separate LAN listener, explicit selected device, existing behavior/queue, current generation/TTL, ACK and dedup. Existing :5080 and :11434 remain loopback. A2 only after H2; validated dialog emotion through explicit physical output mode, no model-driven motion/audio. H0/H1 belong to firmware work; no flashing here.
- Default provider deadline 5 s fake / 30 s Ollama, configurable Ollama deadline 1–30 s; client budget 35 s including final state confirmation. No retries or alternate provider escalation. Existing localized fallback and stop/mute permission recheck remain authoritative. Cancellation is cooperative; no guarantee that the runtime stops GPU work instantaneously.
- Provider enum expansion requires the paired v1 Studio update. Old clients reject Ollama responses; default fake remains compatible.

## Evidence and consequences

API reference: https://docs.ollama.com/api/chat and https://docs.ollama.com/capabilities/structured-outputs; model catalog https://ollama.com/library/qwen3:8b (Q4_K_M, 5.2 GB catalog size, Apache-2.0). No upstream code copied. Runtime version, digest, language quality, capacity, cold/warm latency, cloud-off and physical network evidence remain open. No change to LocalOriginPolicy or listener bindings. See `docs/A1-LOCAL-AI.md` for reproduction and gate evidence. No claim of v0.1, hardware, or A1 real-model acceptance until measured.
