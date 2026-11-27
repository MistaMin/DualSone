# DualSone on OpenPluginSDK: port report, 2026-11-26

Branch `openplugin-port` (from `autogain-fixes` at caf0370), uncommitted. The JUCE tree was removed on the owner's
decision after the core checks were ported (it is in git at caf0370); with it went the Windows build, the Standalone
app, `dlc_render` with `tools/report.py`, and `tools/collect_licenses.py`. OpenPluginSDK main at 19fac89 (the
latest on GitHub at the start), GoodLookin DRI in its tree. Owner's choices: the DSP rewritten in Rust (not a
C++ bridge), the Rust crate in this repo, the JUCE tree removed once the core checks were ported. Machine: Apple M1 Max, macOS 15.7.5, load average 17-32 during the runs (other sessions).

## What was ported

| Part | Rust | From |
|---|---|---|
| DSP core | `src/dsp/core.rs` | `Source/dsp/DualLoudnessCore.h`, line for line, same precision and order |
| Meters, readouts, history | `src/dsp/meter.rs`, `readout.rs`, `history.rs` | `LevelMeter.h`, `ReadoutWindow.h`, `History.h` |
| Parameters | `src/params.rs` | `Source/Params.h`: ids, names, ranges, skews (float, as JUCE computed them), whole steps, value text |
| Plugin layer, state | `src/lib.rs`, `src/state.rs`, `src/shared.rs` | `PluginProcessor.*` |
| Editor | `src/ui/` (theme, well, waterfall, mod) | `PluginEditor.*`, `UI/Theme.h`, `Controls.h`, `ArcWell.h`, `Waterfall.h` |
| Bundles | `scripts/build.sh`, `src/bin/lv2_ttl.rs` | CMake |

## Checks

| Check | Result | Evidence |
|---|---|---|
| Unit, conformance (quick in Debug, full in Release), the JUCE core checks (55 of 56, below) and a render compared with the JUCE 1.1.1 core (within 0.01 dB per 250 ms, 5 settings), editor (7), host behaviour (4), identity (2), state import (4): 73 tests | PASS, Debug (long renders release only) and Release | `cargo test`, `cargo test --release` |
| OpenPlugin quick tier (realtime lint + conformance) | PASS | `run_tests.py --tier quick` |
| OpenPlugin full tier (lint, clippy, release tests, soak 24 seeds, fuzz, bench vs baseline) | PASS 6/6, 88 s; bench within 1 % of the baseline in every case (load 22-87 during the run) | `run_tests.py --tier full`, logs in `target/openplugin-dev/logs/` |
| Soak: the conformance kit over 24 seeds, and a 32-session fuzz | PASS | `tests/soak.rs` (`--ignored`) |
| Strict denormal output (template's `fuzz_strict`) | NOT KEPT: a denormal input comes out 45 ms later (delay x gain, as JUCE); every shell sets flush-to-zero, so hosts never feed one. Recorded as an exception | `tests/soak.rs` |
| Clippy `-D warnings` | PASS | |
| Null against the JUCE build (VST3), port as CLAP library, noise 8 s, 15 settings | PASS all, max 1.8e-7, residual <= -156 dB RMS; Slow Off bit-identical | `null-matrix/*.json` |
| Null through the built shells (VST3, AU, CLAP) against the JUCE build's same format: defaults, Autogain + Input drive, six block-aligned moves | PASS all (VST3 without choice parameters, see below), max 2.1e-7 | `null-shells/*.json` |
| Identity of the built bundles (scan) | VST3 class ids, CLAP id, AU `aufx Dsne OpGr`, AAX `OpGr Dsne jcbb/jccc`, every parameter id, latency: equal to the JUCE release | scan manifests |
| 1.1.1 sessions | the states captured from the signed 1.1.1 bundles load (VST3 component, AU ClassInfo, CLAP, AAX chunk) with every value; the VST3 one also through the built VST3 shell | `tests/state_import.rs`, `tests/fixtures/juce-1.1.1` |
| pluginval 1.0.4, strictness 10, VST3 by path | PASS (SUCCESS, fuzzing included) | `pluginval/pv-vst3.log` |
| Bundles | VST3, AU, CLAP, LV2, AAX built universal (arm64 + x86_64), ad-hoc signed, codesign checks pass | `build-op.log` |
| Editor painting, 2x, release, per tick with audio | closed 5.2 ms median; waterfall 3D 41.7 ms, 2D 22.9 ms (JUCE: 3D 35.7 ms, 2D 16.4 ms). Now a test: the fastest of 10 frames against the JUCE budget (closed and 2D < 33 ms, 3D < 45 ms): 2.0 / 16.4 / 34.1 ms | `examples/screenshot.rs`, `tests/editor.rs` |
| Column fill against the polygon it replaced (plugin-gui-performance) | PASS (mean channel difference < 0.5, no seam); a 0.8 px column fails it (3.99) | `src/ui/waterfall.rs` |
| Screenshots of every look and both waterfall views | looked at: layout, controls, readouts and meters as the JUCE editor | `examples/screenshot.rs` |
| DSP cost | stereo 48 kHz / 512: 1.02 % median of one core (JUCE bench 0.91 %; other harness, machine under load) | `bench/baseline.json` |
| auval, REAPER suite, OpenGrid9 suite, Pro Tools | SKIPPED: the signed 1.1.1 release in /Library has the same ids and shadows a test build in the user folders; moving it aside needs the owner's OK | |
| clap-validator | SKIPPED: not installed | |

## Differences a user can see

- **Fonts.** As in the JUCE build, no font ships: the editor reads the system's own at run time, the ones JUCE
  picked (macOS: Lucida Grande and Menlo, regular and bold; Windows: Verdana and Lucida Console), with JUCE's
  weights, letter spacing and sizes per text (`src/ui/font.rs`). Compared with the JUCE screenshots: Cyber, Modern, Matrix.
  Where the fonts are missing (Linux) the SDK's Source Sans Pro stays. Cost: about 45 ms once, on the first
  editor open; frame times equal within noise (interleaved A/B, 3 rounds, load ~100).
- **Waterfall.** The SDK's editor is one window: the waterfall opens over the meters and sections (WATERFALL
  closes it) instead of in its own window. While it is open the knobs under it cannot be reached.
- **Host bypass.** The VST3, AU and AAX shells crossfade to the latency-delayed input over 10 ms (JUCE: a
  20 ms glide of the gain). Both end on the exact delayed input. In those formats the detectors and Autogain
  keep running through bypass (JUCE froze Autogain's measurement there).
- **VST3 bypass parameter id.** The shell's own (`0x42595053`); JUCE's was `0x62797073`. A host that recorded
  automation of the VST3 bypass switch in an old session loses that lane. Every other parameter keeps its id.
- **VST3 sub-category.** "Fx|Dynamics" (the standard one) instead of JUCE's "Fx|Fx Dynamics".
- **Look switch cost.** The first paint of a look takes 100-250 ms at 2x (its backdrop is rasterised once).

## Limits

- **LV2 sessions from the JUCE build** do not restore: the SDK has no foreign-state route for LV2, and its
  parameter URIs are its own. VST3, AU, AAX and CLAP sessions restore.
- **VST3 null with choice parameters.** The null tool addresses parameters by plain value; JUCE's VST3 reports
  0..1 for choices, the SDK's shell the index, so the tool sends them different modes. Hosts automate with
  normalized values, which agree (Mode and Slow Window null through AU and CLAP).
- **Bit-identity.** The remaining one-LSB differences are float rounding; most likely the C++ compiler fused
  multiply-adds on arm64 (not verified).
- **Ported tests.** 55 of the JUCE build's 56 core checks are ported (`tests/core.rs`, and two in
  `src/dsp/core.rs`). Not ported: the host-bypass crossfade, because bypass now belongs to the SDK's shells.
- **Bench baseline** was stored at load 17: refresh it on a quiet machine.
- `null/` is the first null matrix, superseded: it gave plain values where both builds expect 0..1, so most
  settings were clamped to the same end (and its `moves` case put changes mid-block). `null-matrix/` is the run
  that counts.
