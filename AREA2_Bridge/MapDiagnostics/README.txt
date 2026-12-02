AREA2 layout diagnostics
========================

All coordinates are zero-based MAP cells (x=column, y=row).
The game reads OMap values as zero-based MObjects[] indexes; 254 is a landing marker and 255 means no object.
The game replaces 255 in TMap1/TMap2 with texture index 1 at runtime, which is PRJ Texture002.

Height_Water_Shoreline.png: land height grayscale, water blue, shoreline land cells yellow.
TMap1_TextureIDs.png / TMap2_TextureIDs.png: texture IDs shown with palette colors; use TextureColorLegend.csv.
OMap_ObjectIDs.png: object placements by palette color; use ObjectColorLegend.csv.
TextureCellCoordinates.csv contains actual references only. Textures marked UNUSED have no rows/coordinates.
BridgeNamedObjects.json searches names only; a name match is not proof of purpose.

This tool never edits the input MAP, RSC, or PRJ files.
