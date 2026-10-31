# Scope ledger: Dual Loudness Comp v0.1 (2026-10-31)

Request: build the dual-engine (fast/slow) linear-phase compressor as a JUCE plugin, RMS or LUFS
detection, adjustable attack and release for musical use, and run music from
`/Volumes/Media/Music/Lossless Audio` through it to see how it operates.

| # | Item | Code | GUI | Evidence | Status |
|---|---|---|---|---|---|
| 1 | Audio path adds no phase distortion (delay × gain) | DualLoudnessCore.h | – | core: impulse exact, below-threshold bit-exact, mix 0 exact | verified |
| 2 | Slow engine, BS.1770 loudness detector | core | Slow section | core: K coefficients, EBU 3341 −23.0 LUFS | verified |
| 3 | Fast engine, symmetric lookahead envelope | core | Fast section | core: symmetry 0.005 dB, centred ±0.5 sample, never-late per sample | verified |
| 4 | LUFS or RMS detector | Params `detector` | Main | core: K-weighted offset < 0.5 ms; renders | verified |
| 5 | Adjustable fast attack / release | `fastAttack`, `fastRelease` | Fast | core: ramp tracks attack; recovery tracks release; renders `punch`/`glue` | verified |
| 6 | Adjustable slow attack / release | `slowAttack`, `slowRelease` | Slow | core: 50 % time 140 ms vs 1449 ms; pause hold then release | verified |
| 7 | Lookahead control (transient pass-through) | `fastLookahead` | Fast | core: shift = ramp + window, gain 0 dB at onset | verified |
| 8 | Engines independent | core | – | core: level step moves slow only; crest change moves fast only | verified |
| 9 | Constant, reported latency; automation without jumps | core, processor | meter strip | core + plugin tests | verified |
| 10 | Every parameter has a visible control | Params registry → editor | all | plugin test: 15/15 controls, no overlaps; editor.png | verified |
| 11 | State save/restore | processor | – | plugin test round trip | verified |
| 12 | AU validates | bundle | – | auval.log: AU VALIDATION SUCCEEDED | verified |
| 13 | Music test | dlc_render | – | report.html, stats/, traces/, renders/ | verified (offline) |
| 14 | Loaded and played in a DAW (REAPER/Logic) | – | – | not run | SKIPPED |
| 15 | Listening judgement | – | – | not possible here | needs the user |

## Exceptions and test changes (with reasons)

- `leveller holds through a pause`: tolerance briefly loosened to 2 dB, then restored to 0.1 dB once
  the gate was fixed to stop release in gaps.
- `Fast Attack sets the ramp time`: compares the ramp difference (18 ms ± 10 %) instead of a ratio,
  because the ramp includes the fixed 5 ms detector rise and the S-curve's ends fall inside the
  0.01 dB measurement margin.
- `crest change`: asserts fast GR < −3 dB (was −6, an arbitrary first guess); the claim is directional.
- Envelope symmetry/centring tests use the flat detector; the K-weighted case has its own bound
  (0.5 ms, measured at half depth) because the IIR K-filter's group delay and HPF ringing are
  sidechain properties, not envelope properties.
- Chart palette: the neutral gray reference line fails the validator's chroma floor by design; it is
  dashed as a second cue.

## Not done

- Host tests in REAPER/Logic/Pro Tools (plugin-daw-test), pluginval (not installed), AAX (no SDK path set).
- Oversampling: the fast gain is band-limited by its smoother (attack ≥ 0.5 ms), no oversampled gain stage.
- External sidechain input: not in scope.
- Renders (~770 MB of FLAC) are in `renders/`; delete when listened.
