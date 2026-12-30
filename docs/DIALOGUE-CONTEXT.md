# Dialogue context

Studio sends up to eight recent completed exchanges to the local provider by default. The operator can disable session context in the conversation settings. Each message is capped at 400 UTF-16 code units. The oldest go four at a time. The whole request may hold 32 KB. The Host validates the history and Ollama receives alternating user and assistant messages before the current message.

Clear session removes the browser transcript and future context. No transcript is stored. Facts about the owner are a separate feature that is off at first, with provenance, review and deletion: [ADR-0030](adr/0030-local-memory.md).

The prompt uses the host personality profile and current simulated mood. Humor and tutor controls take precedence. Examples are welcome when useful. Language quality and humor still require manual evaluation with the installed model.