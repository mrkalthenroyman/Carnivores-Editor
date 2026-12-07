Carnivores Ice Age RSC/MAP name audit
=====================================

This audit reads only AREA1-AREA5 RSC and MAP. It does not read or match
HUNTDAT/SoundFX. It records RSC RandomSound/AmbientSound indices and
sample offsets/lengths, parses MAP AmbMap usage, and searches the complete
binary files for literal ASCII/UTF-16LE strings that resemble names.

Important: Resources.cpp reads each RSC random sound as [length][sample bytes]
and each ambient record as [length][sample bytes][16 TRD records]
[RSFXCount][AVolume]. Those runtime audio records have no filename field.
The report therefore distinguishes actual strings from generated record IDs.
