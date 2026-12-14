# Speech preview fixtures

Original test sentences, synthesized locally with eSpeak 1.48.15 at 150 words per minute. WAV assets are mono PCM. No recording of a person, external model, upstream recording or synthesis engine is bundled. The phrases are not the character's final dialogue or voice. Ukrainian voice is deferred to the multilingual voice spike.

Regenerate from a system with eSpeak installed:

```sh
espeak -v en-us -s 150 -w en-US.wav 'Hello! I am your companion. Look at my smile. We are going to have fun together.'
espeak -v pl -s 150 -w pl-PL.wav 'Cześć! Jestem twoim towarzyszem. Zobacz, jak się uśmiecham. Będzie wesoło.'
```
