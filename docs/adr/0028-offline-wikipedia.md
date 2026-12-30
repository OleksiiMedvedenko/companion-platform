# ADR-0028 — Offline Wikipedia for facts

Date: 2026-12-30 | Status: Trial, waits for the owner's opinion

## Context

The local model invents Ukrainian names and places with confidence: a wrong author of "Тіні забутих предків" in most runs.
Stored notes with matching patterns were hardcoding, and full thinking took 10 to 40 s. No cloud and no web access is a standing rule.

## Decision

The model may ask for one article title in a `lookup` field. The Host then searches a downloaded Wikipedia through a local worker,
`scripts/offline-wiki.py`, and asks the model again with up to three introductions of 700 characters. There are no topic lists.
The notes are data in the prompt. The model has no tools, so they cannot start an action. Nothing leaves the computer.
Without the data the Host starts and answers as before.

- Archive: Kiwix `wikipedia_uk_all_mini_2026-10.zim`, 4.4 GB, introductions only, text CC BY-SA 4.0.
  SHA-256 `01c515746863e000e309ca88453b2dac2b97c1ed873fc0aafa5b0600a977b5b4`.
- Reader: `libzim` 4.1.0 from PyPI, GPL-3.0, in its own Python environment and its own process. It is not part of the repository.

## Result

21 checked fact questions: 15 right without it, 20 with it; one run each. Such an answer takes about 5 s instead of 3.
Introductions often lack details, for example the cast of a film, and then the model can still guess.

## Setup and way back

```powershell
$wiki = 'D:\Olek\my projects\Assistant_Koko\KoKo-Temp\offline-wiki'
py -3.12 -m venv "$wiki\env"
& "$wiki\env\Scripts\python.exe" -m pip install libzim==4.1.0
curl.exe -L -o "$wiki\uk-mini.zim" https://download.kiwix.org/zim/wikipedia/wikipedia_uk_all_mini_2026-10.zim
```

The launcher turns it on when both parts exist. Removing the `offline-wiki` folder turns it off.
