# AC-021 | Ukrainian audition, 2026-12-18

The owner reported robotic Windows voices and no uk-UA browser voice. The existing React option enumerates only browser-provided local voices. No new provider has been connected to Studio, Host or firmware.

Offline evaluation workspace only. Downloaded the three Ukrainian high models from https://huggingface.co/rhasspy/piper-voices/tree/main/uk/uk_UA and compared their SHA-256 values with published model pointers. Used Piper 1.9.2, CPU, 22050 Hz. The comparison uses the completed default-speed Mykyta and Oleksa clips, normalized individually with FFmpeg to target -18 LUFS and -2 dBTP. Second clip starts around 17.72 seconds. No audio or models in the source tree. No listening score yet.

- mykyta 081d253cd246d7d4d698c6dd147b74cad498dafd213527887a3a490519138243
- oleksa e5524d8d6b3685abd6daa616edae22c782b1eaa1541c0e5922183cf5f2d155b7
- tetiana 1206d8447b99632badeb63d6132241f76cf551874e5254eb8836db36aed7c85c

The execution environment blocked further synthesis following an unexpected Microsoft network request of unknown content. No cause established. No Tetiana clip produced. Investigate dependency network behavior and require an isolated offline evaluation before deployment. Model licensing and runtime redistribution remain separate review items.

Owner feedback: Oleksa is the provisional preference. Pace sounded slow, with slightly unnatural phrasing. Compared two edits of the completed Oleksa reference. Shortened measured silent intervals over 250 ms by 27 percent, then applied FFmpeg atempo 1.10 and 1.18. A is 13.20 s, B starts at 14.35 s. This edits the audition only. No new synthesis or connection to Studio. No audio stored in the repository.

Owner selected audition B (18 percent pace increase and 27 percent pause shortening) as provisional Oleksa preference. Keep original source evaluation and licensing/network review open; no deployed TTS engine or device audio yet.
