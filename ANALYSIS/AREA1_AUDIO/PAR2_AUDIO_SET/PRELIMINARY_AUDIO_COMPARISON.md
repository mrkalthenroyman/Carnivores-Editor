# Preliminary audio comparison — PAR2 / CALL1 / RandomSound_007

**Status:** Preliminary digital analysis; not an acoustic-listening verdict.  
**Source branch:** `Huntdat-الخاص-بلعبة-Carnivores-1998`  
**Source commit containing extracted WAV set:** `465805733ec5c8bcec6b322dfc1236329785a149`

## Question
Does the long ambient sample `RandomSound_007.wav` (`b_distant_trumpet`) appear acoustically related to the short Parasaurolophus death sample `Para_die2` embedded in `PAR2.CAR`?

## Source integrity and format
All ten WAV assets in this comparison set are PCM signed 16-bit, mono, 22,050 Hz. The six `PAR2.CAR` embedded SFX payloads were extracted byte-for-byte and wrapped in WAV headers only; no resampling, normalization, filtering, time stretching, or fades were applied.

The `PAR2.CAR` parser validated the `Par2` signature, six animation records, six SFX records, 64 Anifx integers, and exact end-of-file alignment. `Anifx` maps the `Par_die` animation phase to SFX index 0, `Para_die2`.

## Durations
| Asset | Duration |
|---|---:|
| Para_die2 | 1.495 s |
| Para_wlk2 | 0.633 s |
| Para_run | 0.785 s |
| Mosh_idle1 | 0.533 s |
| Para_idle2 | 3.091 s |
| Type3_sleeep2quiet | 2.889 s |
| CALL1_A | 1.395 s |
| CALL1_B | 1.427 s |
| CALL1_C | 1.729 s |
| RandomSound_007 | 4.621 s |

## Initial global measurements
Metrics use consistent PCM-decoded samples and windowed FFT analysis. Centroid is a power-weighted spectral centroid estimated with a 2048-sample Hann window and 220-sample hop. The dominant-peak statistics use the strongest FFT bin per 2048-sample frame.

| Asset | RMS | Peak | Power centroid | Median dominant peak |
|---|---:|---:|---:|---:|
| Para_die2 | 0.08651 | 0.4491 | 2443.8 Hz | 247.6 Hz |
| CALL1_A | 0.11241 | 0.5224 | 2205.6 Hz | 258.4 Hz |
| CALL1_B | 0.07285 | 0.3272 | 2235.9 Hz | 279.9 Hz |
| CALL1_C | 0.11125 | 0.5145 | 1890.3 Hz | 215.3 Hz |
| RandomSound_007 | 0.07286 | 0.3401 | 2142.0 Hz | 269.2 Hz |

The similar median dominant-peak regions (roughly 215–280 Hz for these samples) are a broad similarity, not proof of a shared source. Coarse octave-band power-profile cosine similarity between Para_die2 and RandomSound_007 was 0.9449. This comparison is intentionally coarse and should not be treated as a probability of common origin.

## Time-varying spectral comparison
Subsequence dynamic time warping was run on per-frame, normalized log-mel spectral-shape vectors, using four configurations:

| FFT window / Mel bands | Closest candidate to Para_die2 | Score | RandomSound_007 | Score |
|---|---|---:|---|---:|
| 1024 / 16 | CALL1_C | 0.7178 | second | 0.7036 |
| 1024 / 24 | CALL1_C | 0.7176 | second | 0.7051 |
| 1024 / 32 | CALL1_C | 0.7028 | second | 0.6976 |
| 2048 / 32 | CALL1_C | 0.7235 | second | 0.7187 |

The best-matching RandomSound_007 portion was consistently in its later part, approximately 2.59–3.94 seconds depending on feature resolution. CALL1_C ranked slightly ahead in every configuration. The scores are algorithm-specific normalized similarities, **not percentages of shared audio or confidence that two recordings have the same origin**.

## Amplitude-envelope comparison
20 ms RMS-envelope correlation, with no time scaling, found:
- Para_die2 best matched the RandomSound_007 region beginning near 3.04 s, correlation 0.8148, over about 1.48 s.
- Mosh_idle1 also matched a different RandomSound_007 region at 0.8676, showing that a high envelope correlation alone is not unique evidence for a Parasaurolophus death-call relationship.
- Allowing time compression improved the Para_die2 envelope score to 0.9059 at a compression factor of 1.55, aligned near 3.08 s. This should be considered a shape comparison only.

## Raw-waveform identity check
The maximum absolute normalized raw-waveform cross-correlation (signals downsampled by selecting every eighth sample, with no time scaling) between Para_die2 and RandomSound_007 was only 0.13. The CALL1_A / CALL1_B / CALL1_C values against RandomSound_007 were also low (0.1670 / 0.1435 / 0.0837). This does not support an unchanged copy of the same PCM waveform. It does not rule out a different performance, filtering, pitch/time transformation, reverberation, or a common sound-design source.

## Code-path distinction: CALL1 assets
In the original source, `MakeCall()` plays one of the three `fxCall` samples at the player's position. When an eligible target dinosaur is found, it schedules a delayed 3D replay at a calculated position toward that dinosaur. Therefore CALL1_A/B/C are the player's species-targeted hunting-call assets and their spatially delayed replay; they must not be confused with the six embedded SFX in `PAR2.CAR`.

Source:
- [Game.cpp — MakeCall](https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Game.cpp#L573-L610)
- [Game.cpp — delayed spatial answer playback](https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Game.cpp#L895-L920)
- [Resources.cpp — loads embedded CAR SFX and Anifx](https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Resources.cpp#L1234-L1257)
- [Characters.cpp — animation-phase SFX playback](https://github.com/carnivores-cpe/carnivores_original/blob/022cc1761ddd294df8aa0b8035edceecb84ecafb/Carnivores/Characters.cpp#L107-L119)

## Interim interpretation
The analysis supports three careful statements:

1. RandomSound_007 shares a broad low-to-mid frequency profile with Para_die2 and the CALL1 lures.
2. Its time-varying log-mel spectrum is consistently one of the closest matches to Para_die2, but CALL1_C is slightly closer under all four tested configurations.
3. There is no convincing evidence of unchanged raw-waveform reuse. A related vocal timbre, a processed/alternate performance, or a generic sound-design resemblance remain plausible; the data do not yet identify the sample as a Parasaurolophus death cry.

## Next analysis
- Compare segment-wise spectra and harmonic/pitch tracks for Para_die2, the best-matching RandomSound_007 tail, and CALL1_C.
- Inspect whether the final RandomSound_007 section is a natural decay/reverb tail or a second vocal event.
- Preserve human listening as an independent validation step; this report itself contains no listening judgement.
