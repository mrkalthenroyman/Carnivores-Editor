# RandomSound_007 — meaning, placement, and the Parasaurolophus hypothesis

## Working identification
The most defensible functional description of `RandomSound_007` (internal name `b_distant_trumpet`) is:

> A periodic, spatialized, distant trumpet-like ambient vocalization.

It is **not identified in the inspected code as a Parasaurolophus sound**, and the playback path is not triggered by an attack, injury, death, or a particular dinosaur.

## What the original game code proves

### 1. Ambient-system playback, not a creature event
In `Carnivores/Hunt.cpp`, the game:
1. Reads the ambient zone from the player's current `AmbMap` cell.
2. Updates that zone's ambient random-sound timer.
3. When the timer expires, randomly selects an entry from that zone's random-sound list.
4. Calls `AddVoice3dv()` with the selected sample and a freshly randomized 3D position around the camera.

Source: https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Hunt.cpp#L1531-L1555

The position offsets use `siRand(4096)` for two coordinates and `siRand(256)` for the third. The helper `siRand(R)` returns a signed random offset centered around zero.

Source: https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/mathematics.cpp

Consequences:
- The sound is positioned in 3D and can seem to come from somewhere around the listener.
- The point is generated around the camera; it is not the recorded position of a living Parasaurolophus or another identified creature.
- The inspected code does not check for an attack, a wounded animal, a dying animal, or a nearby predator before playing it.
- It is therefore not evidence of an attack scene or a Parasaurolophus death event.

### 2. Why it is heard more often in some areas
The AREA1 sound-reference audit found these random-sound lists:

| Ambient zone | RandomSound indices | Number of entries | Chance of index 7 per selection |
|---|---|---:|---:|
| 0 | 0,1,2,3,4,5,6,7 | 8 | 1/8 = 12.5% |
| 1 | 5,6,7 | 3 | 1/3 = 33.3% |
| 2 | 5,6,7 | 3 | 1/3 = 33.3% |

The selection is `rand() % RSFXCount`, so RandomSound_007 is about 2.67 times as likely per selection in ambient zones 1 and 2 as in zone 0, assuming an approximately uniform random generator. The trigger is the ambient-zone list selected through `AmbMap`, not a direct check for "sea" or "water". This explains why a sound may be repeatedly noticed around the coastline when those cells use zones 1/2, without making the sea itself the literal trigger.

The timer is set from the first random entry's `RFreq`, not independently from the selected sample's entry. In the audited AREA1 groups, the first `RFreq` is 15, so the approximate timing band is 7.5–22.5 seconds (using the game's `rRand` interval calculation).

## Separating the Parasaurolophus call from RandomSound_007

There are two different audio systems:

- `CALL1_A/B/C.WAV`: the selected-target hunting-call samples. `MakeCall()` plays one at the player's position. When a nearby eligible target dinosaur is found, the game schedules a delayed 3D replay toward a calculated point between the player and that target. This can sound like a distant response from an animal.
- `RandomSound_007`: a random ambient sample chosen from an AREA1 ambient group, positioned around the camera. It is not part of the hunting-call response system.

Source for the separate hunting-call code:
https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Game.cpp#L573-L610
https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Game.cpp#L895-L920

For Parasaurolophus itself, `DinoInfo[4]` sets `HearK=1.0`, while the `DangerCall` flag in the inspected species table is set for Allosaurus, Velociraptor, and T-Rex, not Parasaurolophus. Thus the Parasaurolophus call path is not coded as the danger-call that frightens ambient creatures.

Source: https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Game.cpp#L320-L375

## What players and fan references say

A fan-maintained Carnivores Wiki describes Parasaurolophus calls as loud, hollow calls that travel a long distance to reach other animals. This is a community description, not a developer specification:
https://carnivores.fandom.com/wiki/Dinosaur_Call

A separate CarnivoresLodge Reddit discussion dated 29 September 2025 asked about ambient roars/cries that players could not match to visible in-game species. One reply suggested the cries might be unique or edited ambient vocalizations, while also acknowledging that there was no conclusive identification. That discussion does not identify RandomSound_007 as Parasaurolophus:
https://www.reddit.com/r/CarnivoresLodge/comments/1ntqnp7

The broader community idea of mysterious background calls is therefore real, but no verified player consensus or developer statement has been found that names this exact sample as the Parasaurolophus.

## Scientific context: why a Parasaurolophus-like call can sound mournful and far-carrying
Sandia National Laboratories' 5 December 1997 release says its CT-based reconstruction suggested a resonant low-frequency rumble that could change pitch. The researchers described the reconstruction as an approximation because soft tissues and the presence of vocal cords were uncertain. They considered calls or songs for communication/socialization plausible.

Source: https://newsreleases.sandia.gov/scientists-use-digital-paleontology-to-produce-voice-of-parasaurolophus-dinosaur/

The Natural History Museum likewise describes the reconstructed sound as a deep trumpeting bellow and says warning other Parasaurolophus about nearby danger is one possible function; it explicitly notes the real sound is unknown.

Source: https://www.nhm.ac.uk/discover/dino-directory/parasaurolophus.html

This supports a plausible interpretation of a far-carrying herd call or alarm-like communication, but it does **not** prove that the game ambient sound depicts a wounded animal or an attack.

## Current conclusion
- **Confirmed:** RandomSound_007 is an ambient random sound with 3D randomized placement.
- **Confirmed:** It is more likely per random selection in AREA1 ambient zones 1 and 2 than in zone 0.
- **Confirmed:** Its playback is not conditioned on attack/death/injury logic.
- **Plausible, unconfirmed:** Its trumpet-like timbre may have been chosen to evoke a distant large-animal or dinosaur-like call, possibly reminiscent of Parasaurolophus.
- **Not established:** That this sample is a Parasaurolophus voice, a distress/death cry, or an attack event.

## Next research target
Compare `RandomSound_007` against the 1997 Sandia reconstruction audio at the spectral and time-pattern levels. Also inspect the original library source of the generic Carnivores sound effects if a source catalogue or raw recording can be located.
