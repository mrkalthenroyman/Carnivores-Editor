# Sound Ideas source-library clues — interpreting the Para death cry

## Why this lead matters
The user's description of the Parasaurolophus death vocalization is specific: a deep, strained, painful cry with a startled/ambushed feeling, as though a creature is suddenly hurt or trapped. During research, a commercial sound-library catalogue and a fan-maintained sound-usage index revealed source-effect categories that closely match this description.

This is a **source-family clue**, not yet an exact sample identification.

## Official Sound Ideas catalogue
Sound Ideas currently identifies its *Jurassic Dinosaurs Sound Effects Library* as a 665-effect collection. The official product description says some effects were created by morphing real animal recordings, while others were created and fine-tuned in a studio. It lists broad categories including mournful/haunted wails, complex dinosaur battle screams, grunting cries, hoarse growls, guttural rumbles and roars.

Official source:
https://portal.sound-ideas.com/Product/478/Jurassic-Dinosaurs-Sound-Effects-Library

The official catalogue PDF includes several especially relevant entries:

| Sound Ideas catalogue entry | Catalogue ID | Listed duration(s) |
|---|---|---|
| ANIMAL, CALL — MOURNFUL CRY OR WAIL | JUR01-27-01/02/03 | 5 s each |
| ANIMAL, CALL — LONELY, PLAINTIVE, HAUNTED WAIL, ECHO, HORROR | JUR01-28-01/02 | 7 s each |
| ANIMAL, SCREAM — INTENSE, STRAINED, COMPLEX SCREAM: BATTLING DINOSAUR | JUR01-32-01…07 | 2–8 s |
| ANIMAL, SCREAM — VERY HOLLOW, RESONANT, LIKE LOWEST REGISTER HORN NOTE | JUR01-33-01… | 4–8 s |

Official catalogue:
https://portal.sound-ideas.com/Files/SpecificationFile/Jurassic_Dinosaurs_Sound_Effects_Library.pdf

These labels closely align with aspects of the user's description: mournful, plaintive, distant/haunted, strained, battle-like, hollow and resonant. However, these are catalogue labels for source-library tracks; they do not identify which specific track is embedded as `Para_die2` or `RandomSound_007`.

## Evidence connecting the library to Carnivores (community-maintained)
The community-maintained Soundeffects Wiki page for *Carnivores (1998)* lists the following Sound Ideas source effects under "Sound Effects Used":
- ANIMAL, BELLOW — HOARSE, FLUTTERY CRY 01
- ANIMAL, CALL — MOURNFUL CRY OR WAIL 01
- ANIMAL, GRUNT — GRUFF, HOLLOW, RESONANT, GRUNTING CRY 01
- Several dinosaur scream/battle entries, including INTENSE, STRAINED, COMPLEX SCREAM: BATTLING DINOSAUR 01 and 05.

Page:
https://soundeffects.fandom.com/wiki/Carnivores

Important limitation: this is a community-maintained source-identification wiki, not a developer asset sheet, and it does not map these source-library tracks to specific in-game files, species or animations. It is evidence that the library is a plausible source family for Carnivores sound design, not definitive proof for `Para_die2`.

## A particularly revealing candidate source track
The Soundeffects Wiki page for `ANIMAL, SCREAM — INTENSE, STRAINED, COMPLEX SCREAM: BATTLING DINOSAUR 01` states that the source effect comes from the Jurassic Dinosaurs library and describes it as a slowed-down, low-pitched version of one of the squeals from a pig-screech recording. The page lists *Carnivores (1998)* among the games using it:
https://soundeffects.fandom.com/wiki/Sound_Ideas,_ANIMAL,_SCREAM_-_INTENSE,_STRAINED,_COMPLEX_SCREAM:_BATTLING_DINOSAUR_01

This is notably compatible with a low, strained cry that evokes sudden pain or struggle. But the wiki does not say the effect is `Para_die2`, does not identify the creature, and does not specify the context in which it plays. Do not treat it as the proven Para sample.

A second community page identifies `GRUFF, HOLLOW, RESONANT, GRUNTING CRY 01` as a modified excerpt of a wild-boar grunt and also lists *Carnivores (1998)*:
https://soundeffects.fandom.com/wiki/Sound_Ideas,_ANIMAL,_GRUNT_-_GRUFF,_HOLLOW,_RESONANT,_GRUNTING_CRY_01

## What is proven about Para_die2 independently
The original source code ties `Para_die2` specifically to the Parasaurolophus death animation:
- `AnimateCharacters()` sends a zero-health Parasaurolophus to `AnimateParDead()`.
- `AnimateParDead()` enters `PAR_DIE` and calls `ActivateCharacterFx()`.
- `ActivateCharacterFx()` reads the `Anifx` mapping for the current phase and plays the linked embedded SFX at the dinosaur's 3D position.
- `PAR2.CAR` maps `PAR_DIE` (phase 4) to SFX index 0, `Para_die2`.

Source:
https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Characters.cpp#L937-L954
https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Characters.cpp#L107-L121
https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Characters.cpp#L3046-L3049

The death code is cause-agnostic: it responds to zero health. The inspected code does not encode a specific "ambush", "trap", "surprise attack" or special distress state for this sound. The user's interpretation of sudden pain/struggle is an acoustic/emotional reading, not an explicit gameplay narrative.

## What may explain the emotional reading
A plausible sound-design explanation is that a general animal squeal was slowed/pitched down and shaped into a large-creature cry, yielding a hollow, weighty, strained timbre. A library category explicitly described as a dinosaur "battle" scream could plausibly evoke struggle or injury, while a separate "mournful cry/wail" category could explain why some game ambient cries sound plaintive or lonely.

That is a plausible explanation of the effect's emotional qualities, not a claim about the designer's personal intention for a named dinosaur. No direct developer statement about `Para_die2` has yet been located.

## Sound designer context
A 2010 interview with Alexey Menshikov says he began working on the Carnivores series in 1998 as a sound designer:
https://www.playstationlifestyle.net/2010/03/23/psls-presents-alexey-menshikov-founder-and-ceo-of-beatshapers/

This establishes a useful avenue for primary-source follow-up, but the interview does not discuss the Para death cry or identify a particular library sample.

## Separate ambient effect
`RandomSound_007` remains a different asset from `Para_die2`. The game routes it through the ambient random-sound system and randomizes its spatial playback location around the camera. It is not triggered by a Parasaurolophus death or injury event.

Original code:
https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Hunt.cpp#L1531-L1555

The AREA1 audit shows `RandomSound_007` included in all three ambient groups there, but only AREA1 has been fully audited in this work. The user's recollection that similar ambient sounds appear across most islands should be tested by auditing all island sound groups; do not conclude that the effect is sea-specific.

## Current conclusion
- Confirmed: `Para_die2` is played on entry into Parasaurolophus's death animation.
- Confirmed: the source is not assigned an explicit ambush/trap meaning in the code.
- Strong contextual clue: Sound Ideas' Jurassic Dinosaurs collection contains several carefully named effects whose descriptions closely match the user's experience of a mournful, strained, hollow, distant dinosaur cry.
- Community-reported source usage: a Soundeffects Wiki lists several Sound Ideas tracks as used in Carnivores (1998), including a strained battling-dinosaur scream and a mournful cry.
- Not yet proven: that `Para_die2` is one of these precise source tracks; or that `RandomSound_007` is one of the same source tracks.
- Best next test: obtain legal previews of candidate Sound Ideas tracks and compare their waveform/spectral features with the extracted `Para_die2` and `RandomSound_007`, or locate a developer asset sheet/interview directly mapping filenames to catalogue IDs.
