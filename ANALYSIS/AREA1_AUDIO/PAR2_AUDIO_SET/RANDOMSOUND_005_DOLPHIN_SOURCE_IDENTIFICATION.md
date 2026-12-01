# RandomSound_005 — likely dolphin source identification

## Current identification
The player's listening comparison identifies the segment at 1:03–1:06 in the YouTube upload "Sound Ideas Jurassic Dinosaurs - Creature Letting Out a Mournful Wail (extended recording)" as the same sound as AREA1 `RandomSound_005.wav`.

The strongest source-library identification is:

- **Sound Ideas catalogue name:** `ANIMAL, CALL — MOURNFUL CRY OR WAIL 01`
- **Sound Ideas track code:** `JUR01-27-01`
- **Sound Ideas catalogue source filename:** `CREASrce_Animal Call_JUR01-27-1`
- **Catalogue duration:** 5 seconds
- **Underlying source effect:** the **5th cry** in `DOLPHIN — VARIOUS, SEPARATE CRIES W/WAVE, ANIMAL`, from the Lucasfilm Sound Effects Library.
- **Actual emitting animal in the source recording:** bottlenose dolphin (according to the YouTube uploader's description).
- **Processing:** extremely low-pitched and slowed-down version of the dolphin cry; the YouTube uploader says the recording was slowed and pitch-shifted down approximately 20 times.
- **Sound library / post-processing attribution:** Sound Ideas Jurassic Dinosaurs Sound Effects Library. The uploader says the library was created by John M. Peters and initially distributed by The Hollywood Edge in 1997.

## Evidence and confidence

### 1. User-identified match
The user reports that the sound at 1:03–1:06 in the extended-wail YouTube recording is the same sound heard in `RandomSound_005`. This is the key direct listening observation for the present identification.

### 2. Community-maintained source index
The Soundeffects Wiki page for `ANIMAL, CALL — MOURNFUL CRY OR WAIL 01` says it is an extremely low-pitched, slowed-down variant of the 5th cry from the Lucasfilm dolphin recording. The same page lists **Carnivores (1998)** among its uses.

Source:
https://soundeffects.fandom.com/wiki/Sound_Ideas,_ANIMAL,_CALL_-_MOURNFUL_CRY_OR_WAIL_01

This is community-maintained reference data, not an official developer source map. It does not independently map the track code to the specific file `RandomSound_005`.

### 3. Official Sound Ideas catalogue metadata
The official Jurassic Dinosaurs catalogue lists:
- `ANIMAL, CALL`
- description `MOURNFUL CRY OR WAIL`
- internal filename `CREASrce_Animal Call_JUR01-27-1`
- media code `JUR01-27-01`
- duration `:05`

Official catalogue PDF:
https://portal.sound-ideas.com/Files/SpecificationFile/Jurassic_Dinosaurs_Sound_Effects_Library.pdf

### 4. The YouTube extended recording
Video:
https://www.youtube.com/watch?v=lpK42GDWuiE

Title:
`Sound Ideas Jurassic Dinosaurs - Creature Letting Out a Mournful Wail (extended recording)`

The uploader's description attributes the sound to a bottlenose dolphin cry recorded by Skywalker Sound and slowed/pitch-shifted down by approximately 20 times. This is uploader-supplied provenance rather than an official Sound Ideas source note.

### 5. Actual AREA1 game resource
The existing game resource is:
`AREA_SOUND_WAV/Random/RandomSound_005.wav`

Project internal resource name noted in the extracted RSC metadata:
`b_CaughtinSand1`

The extracted PCM payload is 129,792 bytes at 22,050 Hz, mono, signed 16-bit, which gives a duration of approximately **2.943 seconds**. The internal name `b_CaughtinSand1` is a game-side label; it does not establish that the real animal was physically caught in sand.

Direct sample:
https://raw.githubusercontent.com/mrkalthenroyman/Carnivores-Editor/Huntdat-%D8%A7%D9%84%D8%AE%D8%A7%D8%B5-%D8%A8%D9%84%D8%B9%D8%A8%D8%A9-Carnivores-1998/AREA_SOUND_WAV/Random/RandomSound_005.wav

## Important variant distinction
The same catalog has `MOURNFUL CRY OR WAIL 02`, which is described by the community source index as a slowed-down, extremely low-pitched variant of the **6th** cry from the same dolphin-effects source. Its catalog identifier is `JUR01-27-02`. The currently identified likely Carnivores source is **01 / 5th cry**, not 02 / 6th cry.

Reference:
https://soundeffects.fandom.com/wiki/Sound_Ideas,_ANIMAL,_CALL_-_MOURNFUL_CRY_OR_WAIL_02

## Interpretation
The sound is not an actual dinosaur and is not evidence of a creature literally caught in sand. It is most likely a recorded dolphin vocalization transformed into a low, mournful creature call for use in dinosaur/creature sound design. The developers then used a short excerpt or edited version as an ambient sound in Carnivores.

The exact equality between `RandomSound_005` and the specific source track `JUR01-27-01` remains a high-confidence working identification based on the user's listening match and the community-maintained usage index, but should be upgraded to confirmed only after direct waveform comparison against a licensed preview/original source file.
