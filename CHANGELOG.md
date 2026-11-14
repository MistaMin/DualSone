# Changelog

## 1.1.1 (2026-11-14)

- New **Autogain**: matches the output's loudness to the input's (before Input gain), measured in LU on
  K-weighted, gated audio; the make-up shows under the switch. Steady compressed material comes out within
  0.5 LU of the input in every mode (measured 0.02 LU), and the leveller's contrast between sections is kept.
- New **Delta**: plays only what the compression removes (dry minus compressed, before Output and Autogain).
  Compressed + Delta nulls against the delayed input. With Autogain on, Delta also gives back the Input
  gain, so driving Input does not make it louder.
- Both are crossfades of the gain, so the audio path stays delay times gain; host bypass glides them out.
  Sessions from 1.1.0 load with both off.
- The LOUDNESS and CREST readouts are measured over the last 2 s instead of following every 400 ms window:
  loudness is the energy mean (silence skipped), crest the highest value.
- The AUTOGAIN and DELTA captions sit beside their own switches, with a divider between the pairs.

## 1.1.0 (2026-11-01)

- New **Input** gain (-24 to +24 dB) at the start of the signal path, before the meters and detectors.
- Threshold, Input, Output, Crest and the ratios move in whole steps; values show at most three digits
  (seconds from 1000 ms, microseconds below 1 ms) and accept typed units. Sessions from 1.0.0 load with
  each of these values rounded to the nearest whole step and Input at 0 dB.
- Meter ballistics measured against the ArcVu reference (VU rise and fall 295 ms, overshoot 1.1 %).

## 1.0.0 (2026-10-31)

First release.

- Two-engine loudness compressor: a BS.1770 loudness leveller (200 ms, 400 ms or 3 s window) and a
  symmetric lookahead crest engine for transients.
- Phase-clean audio path (delay times gain): bit-exact below threshold, steady-tone distortion at the
  numerical floor, constant 45 ms latency kept through host bypass.
- Four modes (Parallel, Series, Fast-led, Mix) that crossfade without clicks; phase-coherent Mix.
- Four looks (Cyber, Modern, Dark, Matrix) with ArcVu-style lamp meters.
- Waterfall window: 3D spectral waterfall of input against output with slow and total gain reduction,
  and a 2D level history.
- macOS universal (Apple silicon and Intel, macOS 11 or later): VST3, Audio Unit, CLAP, LV2 and AAX.
