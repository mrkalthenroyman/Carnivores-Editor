# PE metadata and imports

Extracted from the uploaded IceAge.exe with GNU objdump 2.44. The binary was not executed.

| Field | Value |
|---|---|
| File format | pei-i386 |
| PE magic | PE32 (0x010B) |
| Machine | Intel 80386 |
| Subsystem | Windows GUI |
| PE timestamp field | Thu Nov 9 16:39:47 2000 |
| ImageBase | 0x00400000 |
| EntryPoint RVA | 0x000073D0 |
| EntryPoint VA | 0x004073D0 |
| SizeOfImage | 0x000CA000 |
| SizeOfHeaders | 0x400 |
| CLR header | absent |
| Export directory | absent |
| Debug directory | absent |
| Symbol table | stripped / no symbols |

## Sections

| Section | RVA | Size |
|---|---:|---:|
| .text | 0x1000 | 0xCDC6 |
| .rdata | 0xE000 | 0x053B |
| .data | 0xF000 | 0x5400 |
| .idata | 0xC8000 | 0x09EE |
| .rsrc | 0xC9000 | 0x096C |

## Static imports

- KERNEL32.dll: file/heap/memory/process/library and locale functions.
- USER32.dll: window, cursor, keyboard, paint, and message functions.
- GDI32.dll: drawing and font functions.
- DDRAW.dll: DirectDrawCreate and DirectDrawEnumerateA.
- WINMM.dll: timeGetTime.

The program dynamically loads a_soft.dll and resolves audio entry points including InitAudioSystem, Audio_GetVersion, AddVoice3dv, SetAmbient3d, SetAmbient, AudioSetCameraPos, AudioStop, Audio_Restore, and Audio_Shutdown.

## Relevant embedded strings

- Carnivores 2
- C2ICON
- HUNTDAT\_res.txt
- weapons, characters, prices
- dino, weapon, acces, area, start
- danger, scaleA, scale0, shipdelta, look, hear, smell, basescore, health, radius, length, mass
- Supply Ship, Bonus

The executable does not contain literal ASCII strings Yeti or Bigfoot. Because creature definitions are supplied through _res.txt and external .car files, the absence of those names in the EXE does not demonstrate lack of Yeti support.
