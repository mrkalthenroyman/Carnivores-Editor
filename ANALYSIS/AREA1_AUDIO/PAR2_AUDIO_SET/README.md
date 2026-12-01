# AREA1 — PAR2 / CALL / ambient audio comparison set

This is an additive analysis folder. No original game asset was modified.

## Folders
- `PAR2_SFX/`: all six PCM payloads embedded in the root `PAR2.CAR`, each wrapped in a standard WAV/RIFF header.
- `CALLS/`: original `CALL1_A/B/C.WAV` samples from `SOUNDFX/CALLS/`, reused without changes.
- `REFERENCE/`: original `RandomSound_007.wav`, reused without changes.

## Extraction details
The original game driver configures its DirectSound PCM buffers as mono, 16-bit, 22050 Hz. The embedded sample records are raw PCM payloads. The extracted files preserve the raw payload bytes exactly; only a standard 44-byte WAV header is added. No normalization, resampling, filtering, fades, or other audio processing has been applied.

## Validation
- Source CAR signature: `Par2`
- Source CAR length: 854986 bytes
- Embedded sound records: 6
- Animation records: 6
- 64-entry Anifx table ends exactly at EOF.
- The manifest records sound payload lengths, durations, animation metadata, Anifx values, and source blob SHAs.

The three CALL files are separate hunting-call samples; they are not the six embedded character SFX. The ambient reference is also a distinct resource.
