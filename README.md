# DualSone

**A two-engine loudness compressor: a BS.1770 leveller and a lookahead crest engine, by OpenGrid.**

![DualSone, Cyber look](docs/images/dualsone-cyber.png)

## Version 1.2.0

- A new engine on OpenPluginSDK (Rust) with the same sound, controls and looks; sessions from 1.0 to 1.1.1 open
  unchanged.
- Windows and Linux downloads (VST3, CLAP, LV2) next to macOS.
- Fixes from the 1.1.1 follow-up work: bypass and Input gain jumps, Slow Window switching, Autogain after Input
  moves, readouts after silence (see `CHANGELOG.md`).

## Download

From the [1.2.0 release](https://github.com/MistaMin/DualSone/releases/tag/v1.2.0) or the OpenGrid Plugin Manager:

| Platform | File | Formats |
|---|---|---|
| macOS 11 or later, Apple silicon and Intel | [DualSone-1.2.0-macos.pkg](https://github.com/MistaMin/DualSone/releases/download/v1.2.0/DualSone-1.2.0-macos.pkg) | VST3, AU, CLAP, LV2, AAX |
| Windows 10 or later, 64-bit | [DualSone-1.2.0-windows-x64-setup.exe](https://github.com/MistaMin/DualSone/releases/download/v1.2.0/DualSone-1.2.0-windows-x64-setup.exe) | VST3, CLAP, LV2 |
| Linux x86_64, glibc 2.34 or later (Ubuntu 22.04 and later) | [DualSone-1.2.0-linux-x86_64.tar.gz](https://github.com/MistaMin/DualSone/releases/download/v1.2.0/DualSone-1.2.0-linux-x86_64.tar.gz) | VST3, CLAP, LV2 |

The macOS installer lets you pick the formats; it is signed with Developer ID and notarized by Apple, and the
AAX is signed with PACE for Pro Tools. The Windows installer installs to the standard `Common Files` folders and
is not code-signed. The Linux archive unpacks to `usr/lib/vst3`, `usr/lib/clap` and `usr/lib/lv2` (copy them to
`~/.vst3`, `~/.clap` and `~/.lv2`, or to `/usr/lib`). There is no Standalone app and no AAX for Windows. The
Windows and Linux builds pass their tests and validators but have not been tried in a host.

## User guide

The [user manual](docs/USER_MANUAL.md) (also installed as a PDF on macOS), the [changelog](CHANGELOG.md) and the
[release notes](RELEASE_NOTES.md).

## What it does

A two-engine compressor modelled on how hearing integrates loudness. The audio path is a pure delay
times a gain, so the plugin adds no phase distortion at all; everything else happens in the sidechain.

- **Slow engine (loudness):** a leveller driven by BS.1770 loudness (200 ms, 400 ms or 3 s window). It holds
  in pauses and gaps instead of releasing, so breaks do not pump.
- **Fast engine (crest):** reacts to 5 ms loudness that stands more than *Crest* dB above the
  programme's loudness. Its gain envelope is symmetric (lookahead), so a transient's gain reduction
  is centred on the transient itself.

In Parallel mode the two engines are independent by construction: a level change moves only the slow
engine, a change in transient content at the same loudness moves only the fast engine.

## Modes

| Mode | How the engines relate |
|---|---|
| Parallel | Independent. The fast engine controls crest, the slow engine loudness |
| Series | Fast → slow: the slow engine hears the signal after the fast gain, so it depends on what the fast engine did |
| Fast-led | The fast engine compresses all level above Threshold + Crest and does most of the work; the slow engine hears what it left |
| Mix | The average of the Parallel and Fast-led gains |

All three gain lanes run all the time, and a mode is a blend of their gains, so switching modes is a
50 ms crossfade between finished gain curves: nothing warms up and nothing jumps.

## Interface

| Cyber | Matrix |
|---|---|
| ![Cyber](docs/images/dualsone-cyber.png) | ![Matrix](docs/images/dualsone-matrix.png) |
| **Modern** | **Dark** |
| ![Modern](docs/images/dualsone-modern.png) | ![Dark](docs/images/dualsone-dark.png) |

Four looks over the same layout, chosen with CYBER / MODERN / DARK / MATRIX in the header. The choice is saved
with the session (a state property, not a host parameter), and new instances open in the look last chosen on
the machine (`OpenGrid/DualSone.settings` in `~/Library/Application Support` on macOS, `%APPDATA%` on Windows,
`~/.config` on Linux).

- **Cyber**: GoodLookinUI Cyb neon knobs, neon keys, glow strokes, chamfered plates, scanlines; cyan is the
  slow engine, magenta the fast engine, yellow the main controls.
- **Modern** (light) and **Dark** (dark grey): flat cards with hairlines, GoodLookinUI `flat_Arc` knobs,
  segmented controls and pill switches; blue is the slow engine, coral the fast engine, graphite the main.
- **Matrix**: phosphor green on black with digital rain, monospace type, square terminal frames with
  bracketed tabs, inverse-video keys, `flat_Led` dot-ring knobs and dot-matrix meter arcs; green is the slow
  engine, lime the fast engine.

**WATERFALL** shows a **3D spectral waterfall** over the meters and controls (WATERFALL again hides it): spectrum slices (20 Hz to
20 kHz, 1/6-octave smoothed, tilted 4.5 dB/octave so pink noise reads flat) receding into depth, newest at the
front, about 2.7 s deep. Each slice is the output spectrum, filled so nearer slices hide the ones behind, with
the input spectrum as a faint line above it: the gap is what the compressor took, frequency by frequency. The
output edge is coloured by that moment's total gain reduction (slow colour at 0 dB toward the fast colour at
12 dB). A gain-reduction wall runs down the right side, as in the 2D view: the slow engine's reduction as one
band and the total (slow + fast) as a second band below it. The input is delayed by the plugin's latency before
analysis, so each slice compares the same audio. The FFTs run on the UI thread only while the 3D view is on
screen. A **3D / 2D** switch in its corner offers the 2D history instead (levels and gain reduction over the
last 10 s on one dB scale).

| 3D | 2D |
|---|---|
| ![3D waterfall](docs/images/waterfall-3d.png) | ![2D waterfall](docs/images/waterfall-2d.png) |

- **Meters** are ArcVu's arc lamp meter, ported from ArcVu's `well` (40 lamps on a shallow arc, lit/unlit
  pairs with a halo, a white peak lamp, seven-segment digits) with ArcVu's ballistics: a second-order VU
  needle model (14 rad/s, damping 0.82) and a peak lamp that holds 3 s, then falls with a 1.6 s time constant (8.7 dB in 1.6 s).
  INPUT and OUTPUT show L (outer row) and R (inner row) with PEAK digits held 5 s; GAIN REDUCTION shows the
  slow (cyan) and fast (magenta) engines, lighting from the right.
- **Header** readouts: loudness (the slow detector, energy-averaged over the last 2 s, silence skipped), crest (the highest of the last 2 s) and latency.
- Knob looks and positions live in `Designs/DualLoudnessComp.csv` (GoodLookinUI design format), embedded at
  build time. The meters draw their static layer once into an image, so a refresh costs well under a
  millisecond.
- Host bypass keeps the 45 ms latency and crossfades to the delayed dry signal, so bypassing never moves
  the track in time.

## Controls

| Section | Control | What it does |
|---|---|---|
| Main | Input | Input gain before the meters and the detectors (-24 to +24 dB, whole dB) |
| | Detector | LUFS (K-weighted, BS.1770) or flat RMS |
| | Mode | Parallel, Series, Fast-led or Mix (above) |
| | Threshold | Slow engine threshold, and the floor for the fast engine (transients that stay below it are left alone) |
| | Mix | Dry/wet. The dry path is delayed by the same latency, so parallel compression is phase-coherent |
| | Output | Output gain (after Autogain, so it stays a trim) |
| | Autogain | Makes the output as loud as the input, measured in LU (below) |
| | Delta | Plays only what the compression takes away (below) |
| Slow | Ratio, Attack, Release | Leveller ratio and one-pole ballistics (50 ms – 5 s, 100 ms – 10 s) |
| | Window | 200 ms (fast loudness), 400 ms (momentary, the default) or 3 s (short-term). 200 ms still follows loudness, not single hits (hearing integrates over roughly 100-200 ms; the fast engine works on 5 ms), so the engines keep separate jobs; it hears a change sooner, which matters most with a short Slow Attack |
| Fast | Crest | How far (dB) a transient may stand above the loudness before it is compressed |
| | Ratio | Fast ratio |
| | Attack | Length of the symmetric gain ramp (0.5 – 30 ms) |
| | Release | Recovery after the hold (5 ms – 1 s) |
| | Lookahead | 100 %: gain is fully down when the transient plays. 0 %: the ramp starts as the transient plays, so the attack passes through (classic compressor feel). The envelope keeps its shape; only its position moves |

### Autogain and Delta

**Autogain** matches the output's loudness to the input's (before Input gain), so you can judge the compression
at equal loudness instead of hearing "louder is better". It is measured in loudness units, not RMS: the audio
the gain acts on is K-weighted (BS.1770: the ear's lower sensitivity below ~100 Hz and the head's +4 dB
presence lift above ~2 kHz) and gated like the leveller (silence and pauses are not measured, so it holds instead of
swelling). Flat RMS lets bass energy decide the make-up, which the ear does not. The compression's gain is
averaged in dB, weighted by that loudness. A power average would let a moment of little compression dominate:
one uncompressed second outweighs 25 seconds 14 dB down. The average favours recent audio (its mean age is a
fifth of the programme heard so far, up to a 10 s memory), so it is right within a second of playback and slow enough to make up the average reduction
without undoing the leveller's work between sections. Moving any setting that changes the compression cuts the
memory to 0.5 s, so the make-up follows a knob within a few seconds. Moving Input holds the memory at 0.1 s while the
leveller settles (three times its longer of attack and release), so the level stays matched while you set the drive;
in those seconds Autogain also follows the leveller's moves between sections. It applies up to ±24 dB and glides like
Output. The amount it applies shows under the AUTOGAIN caption. Measured: steady compressed noise comes out within
0.02 LU of the input (BS.1770 integrated) in every mode; with 4 s loud and quiet sections the leveller's
section contrast changes by at most 0.54 dB.

**Delta** plays the dry signal minus the compressed one, so you hear exactly what the compression removes:
silence below threshold, the transients the fast engine takes, the level the leveller takes. It is taken
before Output and Autogain, so a make-up gain never leaks into it, and the compressed output plus Delta nulls
against the delayed input (1e-7). With Autogain on, Delta also gives back the Input gain: Input is then drive
at constant loudness, so Delta stays at the level of the source instead of getting louder as you drive. Both switches are crossfades of the gain (20 ms), so the audio path is still
delay times gain. Both are host parameters saved with the session. Delta is a monitoring aid and defaults to
off; host bypass glides both out and freezes the autogain measurement, so leaving bypass finds the make-up
where it was.

Latency is constant at 45 ms (2160 samples at 48 kHz) and is reported to the host. Attack,
Lookahead and Mode changes glide, so they can be automated without clicks.

## Artifact-free on any signal

- Steady tones from 20 Hz to 15 kHz under 5-18 dB of reduction come out with THD+N at the float floor
  (worst measured −146.8 dB), in every mode, with both detectors, at the fastest and the
  default attack. A 5 ms window ripples at twice a bass note's frequency; the fast gain holds its
  minimum for an extra 20 ms (10 ms either side, so the envelope stays symmetric) to cover that ripple
  down to 20 Hz. Without it the fastest setting measured −24 dB THD+N at 20 Hz.
- Below threshold the output is a bit-exact delayed copy of the input, in every mode.
- A NaN or infinity from the host passes out with the delayed audio and leaves the detector unharmed.
- Block size does not change the output; parameter and mode automation glides.
- A hit that arrives while the gain is still releasing would meet it at a corner (rising, then
  suddenly falling) and splatter. Lookahead shows the dip coming, so within 6 dB of the releasing gain
  it starts bending down and meets the dip with the same slope (15–25 dB less gain energy above
  200 Hz in that case; at most ~0.2 dB extra reduction at the join).
- Recursive state (attack/release followers, long-term loudness, smoothers) is double precision.
  In float, long time constants at high sample rates stalled the leveller up to 0.9 dB short of its
  target (5 s attack at 192 kHz). The audio multiply stays float: its floor (−151 to −155 dB) is
  within 1–3 dB of a perfect 64-bit result rounded once, and ~25 dB below what a 24-bit file holds,
  so wider audio math would change nothing audible.
- Aliasing of the gain multiply at 44.1 kHz is negligible: at default settings the fold-back of a
  20 kHz tone is −154 dB relative to it; at the fastest settings with 24 dB of reduction it is −68 dB,
  landing above ~19.5 kHz. The multiply is therefore not oversampled (that would add filters,
  latency and pre-ringing).

## How the fast engine stays honest

- Every sample inside a loud 5 ms window gets that window's gain reduction in time (tested sample by
  sample), so a drum hit's leading edge is not let through.
- The reference a transient is judged against ends 10 ms before it, and holds the loudest reading of
  the last 2 s (like the slow release of long-term loudness), so sparse hits are not squashed harder
  than dense ones.
- After silence (song start, playback from mid-song) nothing counts as a transient until 5 ms of
  context exists, and the floor is the programme loudness, so the hit after a break is judged
  against the song, not the break.

## Build from source

OpenPluginSDK (Rust, GoodLookin DRI editor). To hosts it is the same plugin as the JUCE releases 1.0 to 1.1.1:
every id they published is pinned (CLAP id, VST3 class ids, AU `aufx Dsne OpGr`, AAX `OpGr Dsne jcbb/jccc`,
LV2 URI, each parameter's VST3/AU/CLAP/AAX id), it reads and writes their state (sessions open both ways), and
its audio nulls against them.

```bash
cargo test --release                     # unit, conformance kit, core checks, editor, state import
VST3_SDK=<path> AU_SDK=<path> scripts/build.sh   # dist/rust: VST3, AU, CLAP, LV2 (+ AAX with the SDK), universal
python3 tools/build_user_manual.py       # output/pdf/DualSone-User-Manual.pdf from docs/USER_MANUAL.md
cargo run --release --example screenshot -- <dir> 2   # every look and the waterfall, with paint times
```

OpenPluginSDK is expected at `../../Dependencies/OpenPluginSDK` (revision pinned in `scripts/build.sh`). The VST3,
Audio Unit and AAX SDKs come from `VST3_SDK`, `AU_SDK` and `AAX_SDK`, or from a `Dependencies` or `SDKs` folder
next to the repo or its parent. The version lives in `Cargo.toml`. The editor draws with the computer's own Lucida
Grande and Menlo (Verdana and Lucida Console on Windows), as the JUCE build did; where neither is installed (Linux)
it uses Source Sans Pro, which comes with GoodLookin DRI. `scripts/make_installer.sh` signs the macOS bundles and
builds the notarized installer. Windows and Linux are built, tested and validated by the `native-builds` GitHub
workflow (`.github/workflows/native-builds.yml`, `scripts/windows.iss`) with the SDK's
`scripts/windows/build_plugin.ps1` and `scripts/build_plugin_linux.sh`.

`tests/core.rs` holds the JUCE build's core checks and a render compared with the JUCE 1.1.1 core's output.
`tests/fixtures/juce-1.1.1` holds states captured from the signed 1.1.1 bundles (`openplugin-port capture`);
`tests/state_import.rs` loads each one.

Layout: `src/` (DSP in `src/dsp`, editor in `src/ui`, parameters in `src/params.rs`), `tests/`, `bench/` and
`examples/` (benchmark, screenshots), `docs/` (manual and pictures), `tools/build_user_manual.py`, `scripts/`
(builds and installer), `qa/` (test reports), `dsp/` (engine evidence).

## License

The source code is MIT licensed, copyright Marcos Quirino Deida (`LICENSE`). The official binaries are freeware
under `BINARY_LICENSE.txt`. Third-party components and their licences are listed in `THIRD_PARTY_LICENSES.md`;
the licence texts ship in `Licenses/`. VST is a trademark of Steinberg Media Technologies GmbH. Audio Units is a
trademark of Apple Inc. AAX and Pro Tools are trademarks of Avid Technology, Inc.
