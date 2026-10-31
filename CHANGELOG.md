# Changelog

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
