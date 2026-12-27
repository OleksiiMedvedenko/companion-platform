# Speliuk feasibility

Decision: deferred; no package, corpus or model assets imported.

[Speliuk](https://github.com/BonySmoke/speliuk) describes Ukrainian-only
error-span detection, SymSpell candidates and KenLM ranking. Its README
shows `Correction.corrected_text` and span annotations with original offsets
and suggestions. [PyPI](https://pypi.org/project/speliuk/) lists release
0.0.2 (2024-09-15) and an MIT package license. Its documented KenLM model
[Yehor/kenlm-uk](https://huggingface.co/Yehor/kenlm-uk) is separately marked
CC BY-NC-SA 4.0. The dictionary/corpus and other transitive rights need
separate verification before redistribution.

The repository README was available, but this session could not retrieve
individual source files or a pinned commit through the available network
tools. No exact source revision, Windows/Python 3.12 dependency inventory,
warm latency, memory, offline behavior or canonical Companion output was verified.
In particular, its README example does not prove that it corrects
`розкаєени муні щось цікаве`. The current Companion worker already has local
dictionaries and contextual scoring. Adopting Speliuk now would add a second
runtime path without measured gain. Revisit only with exact source revision,
asset hashes/licenses and a D: isolated benchmark against the frozen holdout.
