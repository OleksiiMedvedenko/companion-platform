# ADR-0005: Bounded ingress and output policy

Date: 2026-12-14
Status: Accepted

## Context

The HTTP simulator previously executed transitions directly under a lock. A bounded queue is needed before adding dialogue and device transport. Stop must not wait behind queued sensor events.

## Decision

Use a bounded `Channel<T>` with one reader and 64 pending normal events. Admission is non-blocking: return HTTP 503 when full or closed without consuming the event ID. The host owns the worker lifecycle; the application owns admission and processing. The existing lock remains the state and replay-cache consistency boundary.

Control events (mute, unmute, stop, resume) bypass normal queue admission but use the same state lock and replay cache. They are ordered by lock acquisition, not client timestamps. A transition already committing is not preempted. Stop latches, clears the semantic expression and increments the output generation; resume increments it again. Normal events captured in an earlier generation or processed while stopped are suppressed. Mute permits display but blocks audio and motion policy. Resume does not implicitly unmute.

Queued normal events expire after two seconds measured with the host's monotonic clock. Request cancellation before processing does not consume an ID; an already committed transition is not rolled back. Shutdown closes admission and settles pending requests. Suppressed events consume their ID to prevent delayed replay.

Applied face reactions include a versioned command with correlation ID, host issuance time, generation and a 2-second TTL. A consumer must check current generation, output policy and expiry immediately before use. The command is descriptive until a real dispatcher exists.

## Consequences

Queue capacity, queue age and TTL are initial engineering defaults. No external broker or package is required. Control events can overtake normal events by design. The queue is volatile, single-process and not durable. Command invalidation is a local policy; physical interruption, ACK, sequence, reconnection, command delivery and resource ownership are separate work. There is no hardware safety claim.
