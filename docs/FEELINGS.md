# Feelings: faces, moves and what causes them

The one place that says which feeling shows which face, how the head moves, and what leads to it. Every change of a face, a move, a
vibration, a threshold or a duration changes this page, the code and its test in the same commit. A new feeling starts as a row here.

The tables describe the source. What the robot runs today is in [STATUS](STATUS.md). How a face is drawn: [FACE-DESIGN](FACE-DESIGN.md).
Safety and limits of the motors: [H3-MOTION-PLAN](H3-MOTION-PLAN.md).

## Rules

1. The face decides the move. One feeling has one kind of move, and size, side and count vary by chance.
2. Face, move and vibration come together. Nothing is added after the move.
3. A fine vibration means pleasure. The rough shake means anger, and nothing else.
4. No fixed order and no readable pattern. Only the first strokes after a break are certain: hearts.
5. A hand that resists ends a move at once. A move that a hand cut short is tried once more when the hand is gone.
6. Petting never leads to tears.

## Petting

| Feeling | Face | Head | Vibration | How often |
|---|---|---|---|---|
| Joy | `affection`, hearts | 2 nods of about 14° | Fine | The first stroke ever, or after 10 minutes without one |
| Hearts | `affection`, hearts | 1 or 2 nods of about 13°, a little to the side | Fine | The first 2 or 3 strokes after 3 minutes without one; later 50 to 83 %, more in a good mood |
| Shy | `shy` | About 6° down and up again, once or twice | Fine | 40 % of the rest |
| Smile | `happy` | None | Fine | 40 % of the rest |
| One open eye | `wink` | One lift of about 5°, 6 times in 10, otherwise none | Weakest, always | 20 % of the rest |
| Enough | `skeptical` | One turn of about 9° to a side | None | See the states below |
| Angry | `angry` | One turn of about 8° to a side | Rough shake for 0.5 to 0.9 s | See the states below |
| Offended | `offended` | Fully left or right, 45° to 55°, half of the time also up to 15° higher. Stays there, then back to the middle | None | After the anger |

"The rest" is what hearts leave over. No fond face except hearts comes twice in a row. Sizes vary by 20 %. A finger that only rests on
the head gets a smile, a skeptical or an offended face, by state, without a move.

### States of petting

```mermaid
stateDiagram-v2
    [*] --> Pleased
    Pleased --> Enough: 4.5 to 8 strokes
    Enough --> Annoyed: 1 to 2 more
    Annoyed --> Offended: 2 to 3 more
    Enough --> Pleased: rest
    Annoyed --> Enough: rest
    Offended --> Wary: 50 to 90 s
    Wary --> Pleased: 15 to 30 s, then one careful stroke
```

| State | Answer to a stroke |
|---|---|
| Pleased | Hearts, shy, smile, one open eye |
| Enough | 75 % skeptical, otherwise still a fond one |
| Annoyed | 60 % angry, 40 % skeptical |
| Offended, angry part (the first 10 to 30 % of the time) | Angry |
| Offended, quiet part (the head is turned away) | 70 % offended without a move, 30 % angry |
| Wary, 15 to 30 s after an offence | Skeptical. The next stroke after that is shy or a smile, and only then hearts come back |

- Each petting counts 1, each further stroke in the same petting half. A hand that stays longer than 4 s counts too.
- Without touch one petting is forgotten every 90 s.
- How much is too much is drawn anew after each calm period, and is more in a good mood.
- Offended, it turns away every time, also under a hand that goes on petting: the turn goes before any answer to a stroke. A hand that holds the head is not fought. It tries again every 1.2 s.
- While offended it does not look around. Stop, the joystick, a named move and a photo go first.

## Conversation

| Cause | Face | Head | Mood |
|---|---|---|---|
| Ordinary reply | `neutral` or `happy` | None | |
| Reply that begins with yes | `happy` | Nods twice | |
| Reply that begins with no | `skeptical` | Shakes quickly | |
| Hurtful words | `crying`, else `angry` 65 % or `offended` 35 % | Crying: down and turned away. Angry and offended: none yet | −15 |
| Talking | The mouth moves, with a small speech bubble | None yet | |

The chance to cry is `(60 − mood) / 50`, at most 90 %: none in a good mood, 20 % at 50, 90 % at 15 and below. The language model says whether
the words were hurtful, the PC picks the face. A face from the PC stays up to 6 s.

## Mood

The mood lives on the PC, 0 to 100, 50 at rest. The robot gets it while connected and uses 50 without the PC.

| Event | Mood |
|---|---|
| Petting while pleased or enough | +4 |
| Petting while annoyed or offended | −5 |
| Hurtful words | −15 |
| Time, good mood | −1 every 3 minutes, down to 50 |
| Time, bad mood | Back to 50 in 20 to 60 s; in 60 to 180 s when it was 25 or lower. By chance, counted from the last insult |

The mood changes three things: how often hearts come, how many strokes are too many, and whether hurtful words make it cry.

## Alone

| Cause | Face | Head |
|---|---|---|
| Awake | `neutral`, blinks | Looks around every 6 to 20 s |
| 15 minutes alone | `drowsy`, the eyes fall shut and open | Sometimes sinks and lifts, sometimes a small look |
| 30 minutes alone | `sleepy` | Down; a stroke wakes it, then back to the middle |
| Sad, only by a button in Studio | `sad` | Down, up again afterwards |

## The two vibrations

There is no vibration motor. Both are small moves of the head by the servos.

| Name | What | Where |
|---|---|---|
| Fine | ±1.2° to ±1.8° up and down every 40 ms, sharp steps, during the move, at least 0.8 s. Weakest: ±0.8° to ±1.2°, at least 0.7 s | `buzz`, `buzzMs` |
| Rough shake | ±2.5° up and down with ±1.5° to the sides every 60 ms, after the slight turn | `shakeMs` |

The USB report shows the size of the last fine vibration in tenths of a degree as `buzz`, and the count of each answer as `pets` in the
order hearts, joy, shy, one open eye, smile, skeptical, angry, none. The owner felt sizes from 12 to 17 on
2026-12-30 and said good: they stay.

## Where it is in the code

| What | File | Test |
|---|---|---|
| States, chances, face and move of petting | `firmware/h3-stable/Petting.hpp` | `h3_petting_test.cpp`, `h3_petted_head_test.cpp` |
| How the head does it, both vibrations, protection | `firmware/h3-review/HeadDrive.hpp` | `h3_head_drive_test.cpp` |
| Who goes first, turning away, sad and crying | `firmware/h3-stable/StableMain.cpp` | On the robot |
| Drowsy and asleep | `firmware/h3-stable/Drowsy.hpp`, `Rest.hpp` | `h3_drowsy_test.cpp`, `h3_rest_test.cpp` |
| Yes, no, turns | `firmware/h3-stable/HubMove.hpp` | `h3_head_motion_test.cpp` |
| Mood | `src/Companion.Domain/Behavior/BehaviorReducer.cs`, `src/Companion.Application/Simulation/SimulationService.cs` | `tests/Companion.Tests` |
| Face of a reply, hurtful words | `src/Companion.Application/Dialog/` | `tests/Companion.Tests` |
| Texts in Studio about when a face comes | `src/Companion.Web/src/localization/hubMessages.ts`, `when` | `npm test` |

## Open

- Angry and offended after hurtful words show only the face. They could move as after petting.
- Kind words shorten an offence.
- The language model picks a feeling from a fixed list; moves while talking; colored light by mood.
