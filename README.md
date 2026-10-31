# Dual Loudness Comp

A two-engine compressor modelled on how hearing integrates loudness. The audio path is a pure delay
times a gain, so the plugin adds no phase distortion at all; everything else happens in the sidechain.

- **Slow engine (loudness):** a leveller driven by BS.1770 loudness (400 ms or 3 s window). It holds
  in pauses and gaps instead of releasing, so breaks do not pump.
- **Fast engine (crest):** reacts to 5 ms loudness that stands more than *Crest* dB above the
  programme's loudness. Its gain envelope is symmetric (lookahead), so a transient's gain reduction
  is centred on the transient itself.

The two engines are independent by construction: a level change moves only the slow engine, a change
in transient content at the same loudness moves only the fast engine.

## Controls

| Section | Control | What it does |
|---|---|---|
| Main | Detector | LUFS (K-weighted, BS.1770) or flat RMS |
| | Threshold | Slow engine threshold, and the floor for the fast engine (transients that stay below it are left alone) |
| | Mix | Dry/wet. The dry path is delayed by the same latency, so parallel compression is phase-coherent |
| | Output | Output gain |
| Slow | Ratio, Attack, Release | Leveller ratio and one-pole ballistics (50 ms – 5 s, 100 ms – 10 s) |
| | Window | 400 ms (momentary) or 3 s (short-term) loudness |
| Fast | Crest | How far (dB) a transient may stand above the loudness before it is compressed |
| | Ratio | Fast ratio |
| | Attack | Length of the symmetric gain ramp (0.5 – 30 ms) |
| | Release | Recovery after the hold (5 ms – 1 s) |
| | Lookahead | 100 %: gain is fully down when the transient plays. 0 %: the ramp starts as the transient plays, so the attack passes through (classic compressor feel). The envelope keeps its shape; only its position moves |

Latency is constant at 30 ms + 5 ms (1680 samples at 48 kHz) and is reported to the host. Attack
and Lookahead changes glide, so they can be automated without clicks.

## How the fast engine stays honest

- Every sample inside a loud 5 ms window gets that window's gain reduction in time (tested sample by
  sample), so a drum hit's leading edge is not let through.
- The reference a transient is judged against ends 10 ms before it, and holds the loudest reading of
  the last 2 s (like the slow release of long-term loudness), so sparse hits are not squashed harder
  than dense ones.
- After silence (song start, playback from mid-song) nothing counts as a transient until 5 ms of
  context exists, and the floor is the programme loudness, so the hit after a break is judged
  against the song, not the break.

## Build

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

JUCE is taken from `../Min Comp/HarmonicCompressor/JUCE` (override with `-DJUCE_ROOT=...`).
Targets: the plugin (VST3, AU, Standalone), `dlc_core_tests` (DSP, no JUCE), `dlc_plugin_tests`
(processor + editor; pass a path to write an editor snapshot), and `dlc_render`.

## Offline render

```bash
build/dlc_render_artefacts/Release/dlc_render in.flac out.flac --stats s.json --trace t.csv fastAttack=20 fastLookahead=0
```

Parameter IDs are the ones in `Source/Params.h`. The output is latency-compensated. `--stats` writes
integrated loudness, LRA, crest and gain-reduction statistics; `--trace` writes 10 ms gain and
loudness traces. `python3 tools/report.py <qa folder>` turns a folder of them into an HTML report.
