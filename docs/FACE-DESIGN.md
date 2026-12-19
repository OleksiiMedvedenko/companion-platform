# Face design — Expressive Face

**Checkpoint note (2026-12-16):** React remains the visual source of truth. Guard C++ contains all twelve pose geometries, but only Neutral/Happy diagnostics are enabled; first physical LCD boot observed. Hearts, Soft, full effects and articulation are not fully ported. See [H1 evidence](H1-PHYSICAL-EVIDENCE.md) and [firmware README](../firmware/README.md). Historical renderer design below is preserved; current code determines exact behavior.


Status: I-005.2 | 2026-12-14

## Visual direction

An original screen-based companion with bright blue eyes, a small expressive mouth, a dark display and restrained highlights. The reference images suggest soft organic shapes, a separate round-dot LED style and cartoon emotion markers. The face is drawn in a 320 × 240 logical coordinate space; the browser canvas uses a 640 × 480 backing buffer for sharp display scaling. Hardware rendering performance requires a separate benchmark.

Two styles share one pose and animation model:

- **Soft:** closed cubic curves, configurable gradient, subtle glow, expressive mouth and independent animated details.
- **Dot matrix:** eyes and mouth sampled on a fixed 6-unit grid of individual round dots. Emotion symbols use dotted glyphs, not overlays on solid eyes. No third-party artwork is included.

Default face color is `#63D9FF`. Five presets and a custom RGB color picker are available. Emotion accents retain their semantic colors (pink affection, red anger, amber surprise). Settings remain local to the page; persistence and hardware synchronization are deferred.

## Expression inventory

| Expression | Face and effect |
|---|---|
| Calm | Rounded eyes, small smile, idle breathing and glances. |
| Happy | Crescent eyes, open smile, blush and a short settling bounce. |
| Affection | Squinted smile, blush and independently rising, pulsing hearts. |
| Sad | Sloped eyes, frown, a tear that grows, accelerates down the cheek and fades. |
| Angry | Inward-sloped eyes, grumpy mouth and a pulsing red cartoon anger mark at upper right. |
| Sleepy | Closed curved eyes, tiny mouth and three drifting, fading Z symbols. |
| Surprised | Tall eyes, round mouth, two pulsing exclamation marks and a settling bounce. |
| Curious | Asymmetric eye shapes and a small smile. |
| Shy | Lowered soft eyes, restrained smile and blush. |
| Wink | One closed eye and a sideways smile. |
| Skeptical | One narrowed eye and a tilted smile. |
| Thinking | Smaller eyes, upward gaze bias and sequentially pulsing dots. |

Petting starts a 3.2-second affection preview. Repeated touches renew the effect and timer; manual expression selection cancels it. The selected pose is restored after the timeout. All expressions are preview-only; they do not extend the host emotion enum.

## Motion and priorities

- Blend compatible eye/mouth contours over 360 ms with eased interpolation. An interrupted transition starts from the current blended pose rather than the previous target.
- Blink duration is sampled from 170–240 ms, with occasional double blinks. The first blink is sampled at 1.8–6.5 s, then 1.8–7.4 s after completion. Sleepy suppresses ordinary blinking.
- Glances ease in and out, with random holds of 450–1600 ms, bounded offsets of ±12/±6 units and a small continuous eye drift. Breathing adds a subtle offset and scale change. These presentation intervals do not schedule autonomous speech or other behavior.
- Draw frames using a single requestAnimationFrame loop capped near 60 fps. Stop it on unmount or hidden tabs; manual motion-off and reduced-motion preference render a static representative pose. There is no physical output authority in the browser.
- The lab never sends POST requests or moves hardware; local sample playback is explicitly started by the user. Live mode honors command TTL, output generations, stop/mute and stale-response suppression.

## References and acceptance

REF-005 (Stackchan: Alive) informs layered poses, blinking, gaze, breathing and independent presentation. The implementation uses original Canvas 2D geometry; no upstream code or assets were imported. See ADR-0009 and UPSTREAM-REFERENCES.md.

Review all twelve expressions in both styles at native 320 × 240 and scaled desktop/mobile sizes. Check smooth rapid changes, the full tear cycle, rising hearts, pulsing anger/surprise, drifting Z symbols, repeated petting, reset, keyboard controls, custom colors and all three locales. Check motion-off and OS reduced motion, tab visibility, host offline/recovery and layout. Real listening/speaking layers and hardware rendering remain future slices; live command mapping is implemented in I-005.4.

## I-005.3 — Speech and water impact

Dot Matrix is the initial and reset style. Soft remains selectable. The selected face color is shared by the speech outline; the mouth center stays dark in both styles. Speech overlays the mouth only, preserving the selected eye pose, expression effects and idle motion. The existing expression mouth returns during pauses and after playback.

The local Speech Preview plays an EN or PL synthetic fixture, analyzes the actual waveform and maps RMS to a normalized mouth opening with 38 ms attack and 82 ms release. The current preview varies the wide mouth geometry with amplitude; round and small geometry are available in the model for future timed viseme frames. No phoneme accuracy is claimed. Stop, reset, tab hiding and unmount release audio; motion-off and reduced-motion preserve the static pose even when the sample is audible. The preview has no host or microphone integration.

Sadness uses a 3.2-second cycle: tear growth (0–0.65 s), accelerated fall (0.65–1.65 s), water impact and spreading rings (1.65–2.75 s), quiet interval. Soft tears use translucent glass shading; matrix tears and rings use dots. The impact is within the 320 × 240 display. A static tear is used for reduced motion.

Acceptance: play both samples in both styles; change emotion, color and style during playback; verify a dark mouth cavity, pauses, stop/reset, natural completion, hidden-tab cleanup, motion-off and reduced motion. Observe an entire tear cycle in each style. The final voice, UK speech, viseme timing and host-controlled playback remain v0.3 work. See ADR-0010.

## I-005.3.1 — Articulation and optical polish

Developer review: Dot Matrix preferred; water impact accepted; amplitude-only speech looks repetitive and the Soft drop looks flat. Vary width/height and corner skew continuously using waveform zero-crossing activity and small bounded random targets held for 95–240 ms. Smooth targets over 75 ms and return to the expression pose in silence. This is a presentation heuristic, not phoneme recognition. Keep the hollow center, independent eyes and speech envelope. The Soft droplet has a clipped translucent body, localized reflection, curved lower glint and a more rounded detached silhouette with stretch during the fall. The dot glyph and impact rings remain.

Review the new motion at normal speed and native display size. The synthetic eSpeak samples are technical fixtures, not a candidate product voice. Final visual quality is a developer acceptance decision. Further cosmetic refinements are deferred to I-005.6; real voice and timed visemes remain v0.3. Proceed to I-005.4 after the regression checks.

## Open design debt — speech articulation (2026-12-14)

FACE-001: Developer review after I-005.3.1 still identifies an oval that changes angle and resembles fish-like motion. The existing amplitude/width/skew heuristic is a technical fallback, not an accepted final lip-sync. Do not start another face-only increment before I-005.4/5.

At AC-024 (v0.3), evaluate authored discrete mouth families (closed consonants, narrow, wide, open, rounded, rest) and audio-clock-aligned cues with short interpolated transitions; preserve a dark cavity, independent eye emotion and silence. Prefer provider timing where available; assess offline Rhubarb cues on recorded UK/PL/EN fixtures as a comparison, not a guaranteed streaming recognizer. Use controlled variation only within a chosen mouth family, not arbitrary rotation as the primary speech motion. See REF-019/020 and VOICE-EVALUATION.md. Acceptance: natural visible closures and pauses, no repetitive tilted-oval/fish effect, no stale mouth motion after stop, legibility in both styles at 320 × 240 and owner visual approval.

I-005.4: Live mode maps host `blush` to Affection, `greeting` to Happy and `lookAround` to Curious; these are presentation mappings, not new wire enums. The local lab remains available as a separate view. Its audio does not participate in host output and is released on leaving the view.
