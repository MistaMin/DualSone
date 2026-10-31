# Scope ledger: Dual Loudness Comp, full QA (2026-10-31, 73880d7 + bypass fix + new GUI)

Scope sources: the conversation's requests (no spec document), recorded in `qa/2026-10-31-music`,
`-modes` and `-precision`. Goal stated by the user: an artifact-free, linear, smooth, phase-clean
compressor that works on any signal.

Evidence keys: **core** = `dlc_core_tests` (Release and Debug), **plugin** = `dlc_plugin_tests`
(Release and Debug), **auval**, **reaper** = REAPER suite on the installed bundles (`reaper/`),
**render** = offline renders of music (`../2026-10-31-music`, `../2026-10-31-modes`).

| # | Item | Code | GUI | Evidence | Status |
|---|---|---|---|---|---|
| 1 | Audio path is delay × gain (no added phase shift); bit-exact below threshold in every mode | core | – | core: impulse exact, below-threshold exact all modes, mix 0 exact | verified |
| 2 | Slow engine: BS.1770 loudness leveller, 400 ms / 3 s window | core | Slow section | core: K coefficients, EBU 3341 −23.0 LUFS; reaper: see report | verified (also REAPER VST3 + AU) |
| 3 | Fast engine: symmetric lookahead envelope, never late | core | Fast section | core: symmetry 0.005 dB, centred, never-late all modes | verified |
| 4 | Detector LUFS (K) or RMS | `detector` | Main | core; reaper | verified (also REAPER VST3 + AU) |
| 5 | Adjustable attack/release, both engines (musical use) | 4 params | Slow/Fast | core: ramp and recovery track settings; render variants | verified (also REAPER VST3 + AU) |
| 6 | Lookahead (transient pass-through) | `fastLookahead` | Fast | core: shift and onset gain | verified (also REAPER VST3 + AU) |
| 7 | Threshold (slow threshold, fast floor), Crest, Ratios | params | Main/Slow/Fast | core: quiet-intro and crest tests | verified (also REAPER VST3 + AU) |
| 8 | Modes: Parallel, Series, Fast-led, Mix | `mode` | Main | core: series dependence, fast-led share 87 %, mix between; render per mode | verified (also REAPER VST3 + AU) |
| 9 | Mode / attack / lookahead automation without jumps | core | – | core: glide tests | verified |
| 10 | Mix (phase-coherent parallel), Output | params | Main | core: mix 0 exact; reaper | verified (also REAPER VST3 + AU) |
| 11 | Engine on/off switches | `slowOn`, `fastOn` | Slow/Fast | core; reaper | verified (also REAPER VST3 + AU) |
| 12 | No distortion on steady tones 20 Hz–15 kHz (ripple hold) | core | – | core: worst −146.8 dB THD+N | verified |
| 13 | Smooth join of a hit onto an unfinished release | core | – | core: test fails on c98f621, passes now | verified |
| 14 | Leveller reaches target at long times / high rates (double state) | core | – | core: 192 kHz 0.002 dB (0.71 dB before) | verified |
| 15 | NaN/inf input does not poison the detector | core | – | core | verified |
| 16 | Constant reported latency (45 ms) | core, processor | meter strip | core, plugin; reaper | verified (also REAPER VST3 + AU) |
| 17 | Meters: loudness, crest, slow/fast GR, latency | editor | header + GR well | plugin: meters report GR; editor-cyber.png, editor_p*.png in REAPER | verified (rendered in host, not judged by a person) |
| 18 | Every parameter is a host parameter with a visible control | registry | all | plugin: 16/16, no overlaps; reaper visual sweep | verified (also REAPER VST3 + AU) |
| 19 | State save/restore | processor | – | plugin round trip; reaper reopen | verified (also REAPER VST3 + AU) |
| 20 | Editor lifecycle (open/close/reopen) | editor | – | plugin teardown (Debug, no assertions); reaper | verified (also REAPER VST3 + AU) |
| 21 | VST3 and AU load in a host | bundles | – | auval PASS; reaper | verified (also REAPER VST3 + AU) |
| 22 | Builds clean (Release and Debug) | – | – | 0 warnings each | verified |
| 23 | Listening on music | – | – | renders in `../2026-10-31-*/renders` | needs the user |
| 24 | GUI on GoodLookinUI, cyberpunk look | `Source/UI`, `Designs/DualLoudnessComp.csv` | all | plugin tests (16/16 controls, design 11/11); REAPER visual sweep VST3 + AU | verified (look accepted: needs the user) |
| 25 | ArcVu metering (lamp wells, ballistics) for input, output and GR | `Source/UI/ArcWell.h`, `Source/dsp/LevelMeter.h` | meter row | editor_p*.png in REAPER; paint cost 0.79 ms | verified |
| 26 | Host bypass keeps latency, click-free | `processBlockBypassed` | host | plugin test (bit-exact delayed, click-free) | verified |
| 28 | Four looks: Cyber, Modern, Dark (dark grey modern), Matrix (terminal, distinct from Cyber) | `Theme.h` looks | header switch | plugin tests (each look paints, restored with session); editor*.png; REAPER VST3 Cyber / AU Matrix / VST3 Dark | verified (looks accepted: needs the user) |
| 29 | Row labels (L/R, SLOW/FAST) not clipped; subtitle without "phase-clean" | `ArcWell.h` margin | meter wells | snapshots of all looks | verified |
| 30 | 200 ms slow window (faster loudness) | core `slowWindowSeconds`, `slowWindow` choice 3 | Slow WINDOW keys | core test (reacts before 400 ms and 3 s); REAPER audio sweep; music renders | verified |
| 31 | Waterfall window: input, output, slow and total GR over time | `History.h`, `Waterfall.h` | WATERFALL button | plugin tests (input/output of a point aligned, 1805/1805; snapshots) | verified offscreen; window not opened in a host (it would appear on screen) |
| 27 | Second, modern and clean look; cyber kept; switchable | `Source/UI/Theme.h` looks, `SkinSwitch` | header switch | plugin tests (restored with session, no host parameter, both looks paint); editor-cyber-modern.png; REAPER AU suite in modern | verified (look accepted: needs the user) |
| 32 | Waterfall is a 3D spectral waterfall (2D history kept behind a switch) | `Waterfall3D`, spectrum rings in the processor | waterfall window | plugin tests (3D slice input/output aligned 62/62 columns; snapshots in three looks) | verified offscreen; window not opened in a host |
| 33 | Slow window keys ordered 200 / 400 / 3 s, default 400 ms | `Params.h` choice order, default index 1 | Slow WINDOW keys | plugin tests (state, controls); REAPER suites | verified |
