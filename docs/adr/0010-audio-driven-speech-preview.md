# ADR-0010 — Audio-driven speech preview

Date: 2026-12-14
Status: Accepted

## Context

The face needs a readable open mouth while speaking in both rendering styles. The developer prefers round-dot matrix as the default and requested a glass-like tear with a water impact. Voice providers, microphone capture and physical audio output are not part of v0.1.

## Decision

- Keep speech presentation independent of emotion, gaze and idle animation. Supply a bounded speech frame to the existing renderer; return to the selected expression at silence.
- Draw open mouths with a transparent cavity: an even-odd contour in Soft, an outer dot mask minus the inner contour in Dot Matrix. Increase ring thickness for the dot grid.
- Play original bundled synthetic EN/PL WAV fixtures only on explicit user action. Web Audio analysis uses the actual playback waveform, RMS normalization and separate attack/release smoothing. This is envelope-based motion, not phoneme recognition or timed visemes.
- Keep audio local to the expression lab. Stop/reset, hidden-tab cleanup and unmount release the source and context; motion-off and reduced-motion preferences retain a static face. Live output and host stop/mute integration are separate AC-004/024 tasks.
- Default to Dot Matrix. Model tear growth, accelerated fall, impact and fading rings separately from rendering.
- Follow the developer's frontend formatting: four spaces, double quotes, semicolons and expanded JSX. Provide an optional Prettier configuration without a new package dependency.

## Alternatives

Browser speech synthesis is convenient but does not generally expose its audio waveform to Web Audio. Timed visemes are preferable when a chosen provider supplies them; provider selection and multilingual pronunciation remain v0.3 tasks. No provider, external code or model is imported now.

## Consequences

### Live Studio dialogue presentation

The Live simulation can show the latest completed dialogue emotion briefly and
retain it during explicitly enabled local speech. Browser speech synthesis
does not expose PCM, so the mouth follows start, end and available word
boundaries with a smoothed text-based estimate. Stop, mute and hidden tabs
clear the presentation. Reduced motion keeps a static face.

Speech contours blend from the current expression pose as the mouth opens,
and their curvature follows the blended pose. This remains a browser
presentation. Physical speech and mouth synchronization require the audio
and firmware gates.

The preview works offline without the host after the Studio assets are served. The samples are synthetic test fixtures, not a selected character voice; Ukrainian speech and genuine phoneme timing remain open. No device safety or production audio claim follows from a browser preview.
