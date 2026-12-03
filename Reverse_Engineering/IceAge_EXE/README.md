# IceAge.exe — Static reverse-engineering notes

This directory contains committed notes and selected x86 disassembly excerpts for the executable supplied for the Carnivores Ice Age investigation.

**Analysis method:** static only; the executable was not run. The PE has no usable symbol table or debug directory. This is machine-code disassembly, not recovered original C/C++ source. The complete raw disassembly and extracted strings are supplied separately as a companion archive in the conversation.

## PE identity

- PE32 / Windows GUI / Intel 80386 (32-bit)
- PE timestamp field: 2000-11-09 16:39:47
- Image base: 0x00400000
- Entry point: RVA 0x000073D0 (VA 0x004073D0)
- Sections: .text, .rdata, .data, .idata, .rsrc
- No CLR runtime header; not a .NET assembly
- Symbol table stripped; no useful function names

The binary contains the internal strings "Carnivores 2" and "C2ICON". These strings alone do not prove that it is not the Ice Age executable; shared engine lineage and external HUNTDAT resources must be considered.

## Resource loader

The executable contains a parser for HUNTDAT\_res.txt. Relevant observed addresses:

- 0x00401425 calls 0x00406E00.
- 0x00406E0D passes HUNTDAT\_res.txt to file-opening routine 0x00407180.
- 0x00406E56 / 0x00406E75 / 0x00406E94 dispatch the weapons, characters, and prices sections.
- String keys include dino, weapon, acces, area, start, danger, scaleA, scale0, shipdelta, look, hear, smell, basescore, health, radius, length, and mass.

See Key_Disassembly_Extracts.asm, PE_Metadata.md, and Yeti_AI19_Investigation.md.

## Scope boundary

The analysis uses the published source snapshot at carnivores-cpe/carnivores_original only for comparison, and the Ice Age HUNDAT data in this repository branch. No community engine fork is used as evidence for the original executable.
