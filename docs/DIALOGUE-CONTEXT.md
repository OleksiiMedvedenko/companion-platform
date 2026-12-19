# Dialogue context

Studio sends up to three recent completed exchanges to the local provider by default. The operator can disable session context in the conversation settings. Each message is capped at 400 UTF-16 code units. Older exchanges are removed to fit the HTTP body budget. The Host validates the history and Ollama receives alternating user and assistant messages before the current message.

Clear session removes the browser transcript and future context. No durable memory is stored. Long-term memory remains a separate opt-in feature with provenance, review and deletion controls.

The prompt uses the host personality profile and current simulated mood. Humor and tutor controls take precedence. Examples are welcome when useful. Language quality and humor still require manual evaluation with the installed model.