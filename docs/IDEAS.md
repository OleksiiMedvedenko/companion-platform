# Owner ideas

One list of everything the owner asked for, from the first plan of 2026-12-13 to now. Details stay in the linked
plans. New ideas go here first. Done means seen on the robot or used on the PC; everything else is open.

| Area | Idea | State |
|---|---|---|
| Life | Blinks, moves the eyes, shows moods | Done |
| Life | Looks around by itself in all directions, varied speed, also without the PC | Done, see [motion plan](H3-MOTION-PLAN.md) |
| Life | Smile and blush for a touch, hearts for a stroke | Done |
| Life | Longer and wider moves | Done |
| Life | Rests, falls asleep, a stroke wakes it | Done |
| Life | Drowsy before sleep: fights to stay awake, one eye peeks, the head nods now and then | Done |
| Life | Head lifts a little while stroked | Done |
| Life | While it fights sleep (minutes 15 to 30): small moves each time it wakes up for a few seconds, the head nod alone is not enough | On the robot since 2026-12-28, the owner still looks at it |
| Life | Faster answer to petting: with the hearts the head moves in less than 1 second and clearly pushes back into the hand | On the robot since 2026-12-28, the owner still looks at it |
| Life | Petting is not predictable: hearts and the lift of the head vary at random, not always the same three moves. The mood and the time since the last petting decide | On the robot since 2026-12-29, accepted by the owner. Next build: every petting also moves the head visibly, the wink stays rare |
| Life | More return while stroked, a vibration into the finger | On the robot since 2026-12-29 but hardly felt: ±1° every 40 ms is too weak. In `150eb7bb` the owner felt a shake, not a vibration; it stays for anger only. On the robot since the same evening: fine and sharp, during the move; accepted by the owner. No vibration motor is documented, so the head trembles, like a purr |
| Life | Woke up by itself on 2026-12-28 while the owner slept, and stayed awake | Cause unknown. On the robot since 2026-12-29, a night still to be seen: a touch under 0.7 s no longer wakes it, and the USB report names what woke it |
| Life | Petted too often: gets annoyed, or answers with a sarcastic, funny remark; the mood decides | Annoyed face and turning away: on the robot since 2026-12-29, the owner likes the skeptical face. Next build: less patience, and the robot tells the PC, which says a short sarcastic remark. The local model writes it, the voice of the PC speaks it, a switch in Studio turns it on, off by default: the owner wants it later. By the speaker of the robot after stage 5 |
| Life | Petting the head of the robot also lifts the mood on the PC; seen 2026-12-29: 17 pettings, mood stayed 53 | Open |
| Life | Reacts to being shaken and to light | Open |
| Life | Color lights that fit the mood | Open |
| Emotions | While it speaks: a very small speech bubble beside the mouth with three changing dots, no words | On the robot since 2026-12-29, accepted by the owner |
| Emotions | The same speech bubble on the face in Studio | Open |
| Emotions | The mood of Companion also falls with time or after annoyance; today it only rises | Open, PC |
| Emotions | Head down when sad | On the robot since 2026-12-29, accepted by the owner: lowers to 5° and rises slowly |
| Emotions | Sad without a tear | On the robot since 2026-12-29, accepted by the owner |
| Emotions | Crying as its own state, only from hurtful words and more often in a bad mood: another face than sad, a tear, the head turns away, its own button in Studio | Written, in the feelings build that waits for approval |
| Emotions | Offended: kind words from the owner, such as an apology, shorten it. The PC judges the words, the robot forgives sooner. First typed in Studio or said to the PC, by the microphone of the robot after stage 5. How long it takes is already random, 20 to 60 seconds | Open, after the feelings build |
| Emotions | The language model picks a feeling for a reply from a fixed list; the robot alone decides the move, so a wrong pick is harmless. Today a conversation gives neutral and happy, and angry, offended or crying after hurtful words | Open, after crying |
| Moves | Nod for yes, shake for no | Done, 2026-12-28 |
| Moves | A quicker shake for no | On the robot since 2026-12-29, accepted by the owner |
| Moves | A matching face on the display during yes and no | On the robot since 2026-12-29, accepted by the owner |
| Moves | Moves while talking | Open |
| Moves | "Look left, right, up, down", spoken degrees | Open |
| Moves | Joystick in Studio with the camera picture | Joystick with a single photo beside it: on the robot since 2026-12-29, accepted by the owner. A live picture, also during a move: on the robot since 2026-12-31. Later: more pictures a second, less delay, a better looking joystick |
| Moves | Turns to a face | Open, AC-044 |
| Speech | Push to talk and local voices on the PC | Done |
| Speech | Companion hears and speaks by itself, mouth follows the voice | Open, stage 5 |
| Speech | Wakes up to its name, can be interrupted | Open, after 1.0 |
| Speech | Better voices | Open |
| Speech | Change the language by voice | Open, manual choice is done |
| Character | Witty, a little sarcastic, serious when needed | Partly, quality goes on |
| Character | Starts a conversation by itself, quiet hours | Open, AC-032 |
| Character | Sliders for humor, sarcasm and talkativeness | Open |
| Memory | Remembers facts and shared jokes between conversations | Facts: built, [ADR-0030](adr/0030-local-memory.md). Shared jokes: open |
| Memory | Profiles, guest mode, private memories stay private | Open, AC-033 |
| Memory | Teaches English and Polish, own dictionary | Open, AC-035 |
| PC | Greets at login or when somebody comes | Open, simulated only |
| PC | Dances and lights up to music | Open, AC-041 |
| PC | Comments events in PoE 2 and other games, never plays | Open, AC-042, deferred by the owner |
| PC | Tells when a build, a test or a coding agent is done | Open, AC-043 |
| PC | Timers, notes, tasks with confirmation | Open, AC-050–055 |
| Later | Phone app, cloud status, access from outside | Open, AC-060–064 |
| Later | Starts with the PC by itself, updates over the air | Open |
| Later | Printed arms, better camera, presence sensor | Experiments after 1.0 |
| Technical | Faint sound at rest | Open |
| Technical | Brighter photos in a dim room | Done, 2026-12-28 |
