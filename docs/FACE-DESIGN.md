# Face design — Expressive Face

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
- The lab never sends POST requests, speaks or moves hardware. The separate host panel is read-only. Future live mode must honor command TTL, output generations, stop/mute and stale-response suppression.

## References and acceptance

REF-005 (Stackchan: Alive) informs layered poses, blinking, gaze, breathing and independent presentation. The implementation uses original Canvas 2D geometry; no upstream code or assets were imported. See ADR-0009 and UPSTREAM-REFERENCES.md.

Review all twelve expressions in both styles at native 320 × 240 and scaled desktop/mobile sizes. Check smooth rapid changes, the full tear cycle, rising hearts, pulsing anger/surprise, drifting Z symbols, repeated petting, reset, keyboard controls, custom colors and all three locales. Check motion-off and OS reduced motion, tab visibility, host offline/recovery and layout. Listening/speaking layers, hardware rendering and automatic host-driven emotion selection remain future slices.
