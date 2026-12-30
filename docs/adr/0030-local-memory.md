# ADR-0030 — Memory of the owner on this computer

Status: accepted, 2026-12-30. The owner approved the plan. Not yet tried by the owner.
Changes [ADR-0003](0003-local-storage.md) and [ADR-0012](0012-studio-dialogue-session.md).

## Decision

- **What is kept**: short facts that the user states about themselves, each with the user's own words and the date. No transcripts, sound or pictures.
- **Consent**: memory is off until the owner turns it on in Studio, page "Character and look". Health, money, beliefs, politics, intimate
  life, passwords, addresses and other people's troubles wait for a confirmation. The model never sees a fact that waits.
- **Who decides**: the local model proposes one change in the same answer that holds the reply (`memory`: null, or `save`, `private`,
  `forget`). The Host checks length, repeats and that a line to forget was really shown. Nothing is decided by lists of words in the code.
- **Where**: one SQLite file, `%LOCALAPPDATA%\CompanionPlatform\memory.db`. `COMPANION_MEMORY_DATA` names another folder for tests. The file is
  not encrypted: whoever can open the Windows account can read it. Nothing is sent to the internet.
- **Control**: the owner sees every fact with its source, can confirm or forget one, forget all and save a copy as JSON. Deleted text is
  overwritten in the file. The user can also say "forget that ...".
- **Limits**: 200 facts, then the oldest go. At most 30 go into the prompt: those that share words with the question first, then the newest.
- **Failure**: a broken or locked file turns memory off. The conversation goes on.

## Microsoft.Data.Sqlite instead of EF Core

ADR-0003 planned EF Core. Two small tables do not need it. The schema version is in `PRAGMA user_version`. Come back to EF Core if
the data grows into several related tables.

## Longer conversation

Studio sends up to eight completed turns instead of three and drops the oldest four at a time. Then the model server can reuse what it
has read. A chat request may hold 32 KB, other requests still 4 KB. The context of llama-server grew from 4096 to 6144 tokens, about 0.2 GB more on the card.

## Not here

Roles and guests (AC-033): the owner decided that everyone is the owner for now. Before anyone else uses the robot, memory needs them.
Every row already has a profile name. The reply still says `privacyMode: guest`, because no person is recognised.
