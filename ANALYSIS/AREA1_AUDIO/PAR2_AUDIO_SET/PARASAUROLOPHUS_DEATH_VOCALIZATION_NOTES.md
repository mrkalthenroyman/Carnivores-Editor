# Parasaurolophus death vocalization — code and community notes

## User observation
The death sample `Para_die2` has a deep, strained, almost startled or distressed character. It may evoke an animal suddenly attacked, ambushed, or caught in a trap. This is a valid listening impression to preserve as an observation, but it is not proof of a trap or ambush event.

## What source code confirms

### Death animation invokes the sound
In `Characters.cpp`, `AnimateCharacters()` dispatches a Parasaurolophus with zero health to `AnimateParDead()`:
https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Characters.cpp#L3046-L3049

On entering the death phase, `AnimateParDead()` sets `Phase = PAR_DIE` and calls `ActivateCharacterFx(cptr)`:
https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Characters.cpp#L937-L954

`ActivateCharacterFx()` obtains the sound index from `Anifx[cptr->Phase]`. For the Parasaurolophus data, phase 4 (PAR_DIE) maps to SFX index 0, `Para_die2`. The routine plays the sound spatially at the dinosaur's location, unless the player is too far away or the underwater condition prevents playback:
https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Characters.cpp#L107-L121
https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Resources.cpp#L1234-L1257

Therefore, the interpretation "this is the Parasaurolophus death vocalization in the game" is strongly supported by the code path, not merely by the SFX filename.

### The game does not encode a trap/ambush meaning
The inspected death routine is entered because the creature's health is zero. The shot-resolution path in `Game.cpp` reduces its health or sets it to zero; the source does not attach a semantic label such as "ambushed", "trapped", or "surprised" to the death sound:
https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Game.cpp#L660-L681

The audio is tied to the death animation transition, not to a distinct trap/ambush trigger.

## Player/community recollections
A community-maintained Carnivores Wiki describes the original game's Parasaurolophus call as a loud, hollow call that travels a long distance to reach other animals:
https://carnivores.fandom.com/wiki/Dinosaur_Call

That is a useful match for the user's recollection of a strange, distant, hollow Para call. It describes the **normal species call / hunting-call effect**, not the death sample, and it is fan documentation rather than a developer statement.

A September 29, 2025 Reddit discussion asks about unidentified ambient cries/roars that players could not match to visible dinosaurs. A reply on October 4 says the sounds seemed unique or edited as native-animal-like ambience, while noting no conclusive identification:
https://www.reddit.com/r/CarnivoresLodge/comments/1ntqnp7

This thread supports the existence of a player discussion about mysterious ambient calls, but it does not identify `RandomSound_007` or explicitly call it the Parasaurolophus.

## Scientific context
A 1997 Sandia / New Mexico Museum reconstruction proposed that Parasaurolophus could produce a resonant low-frequency rumble that changes in pitch. The researchers discussed possible social calls, but emphasized uncertainty about missing soft tissues and vocal cords:
https://www.sandia.gov/labnews/1997/12/19/dinosaur-story/
Scientific American's December 15, 1997 article described the reconstructed sound as a deep, rumbling cry of warning with rich vibrato:
https://www.scientificamerican.com/article/dino-roar/

These sources can explain why a game designer might choose a deep, resonant, far-carrying bellow for the animal. They do not establish the true sound of a dying Parasaurolophus, nor do they prove that a distress/ambush call was recorded in the game.

## Current interpretation
- Confirmed game role: `Para_die2` is played on entry into the Parasaurolophus death animation.
- User's acoustic interpretation: deep, strained cry, evoking sudden injury or distress.
- Not established: that the sound specifically means a trap, ambush, predator attack, or natural death call.
- Community recollection: normal Parasaurolophus calls are described as hollow and long-distance; players have separately discussed unidentified distant ambient cries.
- Open hypothesis: `RandomSound_007` may use a similar resonant vocal timbre or sound-design palette, but it is a separate ambient asset with a randomized 3D position, not a death-animation asset.

## Next questions
1. Does the later section of `RandomSound_007` match the structure of `Para_die2` after accounting for different duration and spatial processing?
2. Does the 1997 Sandia reconstruction share a similar pitch/harmonic trajectory?
3. Can we find a developer-era sound catalogue, production note, or more specific player discussion assigning one of the mysterious ambience cries to Parasaurolophus?
