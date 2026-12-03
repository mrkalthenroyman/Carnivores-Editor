# Yeti / AI=19 — findings and unresolved questions

## Direct evidence from IceAge.exe

The uploaded executable is PE32 / x86. It was inspected statically and never run.

The executable loads HUNTDAT\_res.txt and parses resource sections called weapons, characters, and prices. Its embedded keys include dino, danger, scaleA, scale0, shipdelta, look, hear, smell, basescore, health, radius, length, and mass.

This confirms a data-driven creature/resource architecture. No literal Yeti or Bigfoot string was found in the EXE's extracted ASCII/UTF-16 strings. That absence is not evidence against Yeti support because creature names and model filenames are provided externally by HUNTDAT data.

The file also contains Carnivores 2 and C2ICON. Its PE timestamp field is November 9, 2000. These are facts about the binary, not conclusive proof of the product version.

## Comparison against the published source snapshot

Reference: carnivores-cpe/carnivores_original, commit 022cc1761ddd294df8aa0b8035edceecb84ecafb.

In the published Ice Age Hunt.h, AI_BIGFOOT is 3, not 19. Values 10–18 are defined for the hunting animals, with Bear at 18; there is no AI=19 definition in that file.

In the published Ice Age Characters.cpp, AnimateCharacters() has an empty case for AI_BIGFOOT (value 3) and no case 19. ResetCharacter() assigns AI and the character animation-data pointer from DinoInfo and ChInfo using the character type. AnimateBear() reads its animations and sounds through that per-character pointer, so its logic is data-driven; this alone does not prove Yeti uses that routine.

The Ice Age Hunt2.cpp snapshot comments out the AnimateCharacters() call in ProcessGame(), while the Carnivores 2 source calls it. This is a mismatch inside the published source snapshot. It must not be used to claim the user-observed executable cannot animate Yeti. The executable may differ from that source snapshot.

The Ice Age CheckAfraid() code skips AI values below 10 and applies sight/scent detection to hunting creatures at 10 and above.

## User branch resource data

The Ice Age _RES.TXT in this repository branch lists Yeti as hunting AI=19 with model file bigfoot.car. The file is supplied separately from the executable, consistent with the binary's data-driven resource parser.

## Current conclusion

Confirmed: the executable parses external creature definitions and the resource keys needed to configure creature behavior. Confirmed: the user's Ice Age resource data assigns Yeti AI=19 and bigfoot.car. Confirmed: the published original-source snapshot does not cleanly describe the runtime behavior reported by the user.

Not yet confirmed: the exact binary routine selected for AI=19, whether it reuses AnimateBear() or another routine, and the complete binary equivalent of AnimateCharacters(). The function dispatch was not identified with enough confidence in this static pass, so no specific routine is asserted as the Yeti handler.

The full machine-code disassembly is the next basis for tracing those calls. A proper source-level reconstruction will require further function-boundary and data-structure analysis, or controlled dynamic tracing against the exact game build.
