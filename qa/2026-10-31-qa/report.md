# QA report: Dual Loudness Comp (2026-10-31)

Workflow: `plugin-qa` (ledger, static checks, tests, Release install, validators, REAPER host suite, screenshots,
fixes, report). The GUI was replaced during the run at the user's request (GoodLookinUI, cyberpunk look, ArcVu
meters); every check below was run again on the new GUI.

```text
Scope: 31 items (ledger.md), 30 verified, 1 needs the user (listening; the looks are yours to accept); the waterfall window is verified offscreen, not opened in a host
Builds: Release and Debug, arm64, macOS 11.0, VST3 + AU + Standalone, ad-hoc signed; build class modern (macOS 11.0),
        legacy not published. Uncommitted changes on top of 73880d7 at the time of the run (committed with this report).
```

## Checks

| Check | Result | Evidence |
|---|---|---|
| Build warnings, Release / Debug | PASS, 0 / 0 (toolkit headers treated as system headers) | `build-warnings-*.txt` |
| Core DSP tests (30), Release and Debug | PASS | `core-tests-*.txt` |
| Plugin tests (11), Release and Debug, no JUCE assertions | PASS | `plugin-tests-*.txt` |
| GUI coverage: every parameter a visible, non-overlapping control | PASS, 16/16 (by construction from the registry, checked at runtime) | plugin tests |
| Design file covers exactly the knob parameters | PASS, 11/11 | plugin tests |
| auval (AU) | PASS, AU VALIDATION SUCCEEDED | `auval.log` |
| VST3 class IDs, 32 hex | PASS (`ABCDEF019182FAEB4D6E6370446C6370`, controller `...1234ABCD...`) | moduleinfo.json |
| No shadowing system-folder copies | PASS | `/Library/Audio/Plug-Ins` checked |
| REAPER suite, VST3 (load, finite, deterministic, editor, audio sweep, visual sweep, state, 5 reopen cycles) | PASS | `reaper-gui-vst3/`, `reaper-final-vst3/` |
| REAPER suite, AU | PASS | `reaper-gui-au/` |
| REAPER suites after the modern look: VST3 in cyber, AU in modern | see `reaper-skins-*/` | the machine default was set to modern for the AU run, then removed |
| REAPER after four looks: VST3 Cyber, AU Matrix | PASS (all checks) | `reaper-four-vst3-cyber/`, `reaper-four-au-matrix/` |
| REAPER after four looks: VST3 Dark | audio sweep, state, editor lifecycle PASS; visual sweep not reliable in this harness (below) | `reaper-four-vst3-dark*/` |
| In-process visual sweep: every parameter changes the editor, all four looks | PASS, 16 x 4 | plugin tests |
| Waterfall: a point's input and output are the same audio | PASS, 1805/1805 within 0.5 dB | plugin tests |
| Host bypass keeps latency, click-free | PASS (bit-exact delayed input; step 0.767 < signal 0.793) | plugin tests |
| 40 random parameter states mid-stream: finite, audible | PASS | plugin tests |
| Meter paint cost | PASS: 0.79 ms per refresh offscreen (was 5.2 ms before caching) | plugin tests |
| CPU in REAPER (hidden, interleaved) | stopped +1-2 %, playing +6 % of one core with the editor open | below |
| pluginval | SKIPPED: not installed (downloading needs your OK); would cover VST3 parameter/threading fuzzing | |
| VST3 SDK validator | SKIPPED: not built by this project | |
| AAX / Pro Tools | SKIPPED: no AAX SDK configured, AAX not built | |
| Logic Pro | SKIPPED: not installed (auval and the REAPER AU suite cover AU loading) | |
| Studio One | SKIPPED: installed, but no host is promised by the product; GUI-driven test only | |
| Listening | NEEDS THE USER | renders in `../2026-10-31-*/renders` |

### CPU (REAPER 7.80, hidden instance, M1 Max, 10 s means, editor closed then open, two rounds each)

| Transport | Closed | Open | Note |
|---|---|---|---|
| playing, before repaint-on-change | 10.2 / 10.2 % | 18.6 / 19.7 % | `sample`: our painting ~2 %, audio ~1 %; the rest is window compositing |
| stopped, after | 8.1 / 8.4 % | 10.0 / 9.2 % | |
| playing, after | 10.0 / 10.2 % | 15.8 / 16.7 % | load average 4.3-5.4 throughout |

## Exceptions (`reaper-exceptions.txt`)

- NEW `visual:Bypass`: JUCE's VST3 host-bypass parameter and REAPER's own bypass; the host draws these controls.
  Bypass behaviour is tested in the plugin tests.
- NEW `visual:Wet`, `visual:Delta`: REAPER's per-FX controls, not plugin parameters.
- NEW context `Fast On @ Fast Crest=0`: the fast engine is idle on the generated test signal at default settings,
  so its switch is tested with the crest threshold at 0 dB (not excused).
- Fast Ratio / Attack / Release / Lookahead pass as CONDITIONAL (they act once the fast engine compresses); the
  GAIN REDUCTION meter's FAST row shows when that is.

## Fixes made

- **Host bypass shifted the audio 45 ms early** (JUCE's default bypass passes undelayed audio while the host keeps
  compensating; JUCE asserts this in Debug). `Source/PluginProcessor.cpp` `processBlockBypassed`: runs the same
  delay and crossfades over 20 ms to the delayed dry signal; detectors keep running. Test: bypassed output is
  the input delayed by 2160 samples, bit for bit, and switching is click-free.
- **Test harness teardown** (`tests/PluginTests.cpp`): deleted the editor without `editorBeingDeleted()`, which
  tripped two JUCE assertions in Debug. Hosts call it; the test now does too. Debug runs are assertion-free.
- **GUI replaced** (user request): GoodLookinUI controls and plates, ArcVu-ported lamp meters with ArcVu ballistics
  (`Source/dsp/LevelMeter.h`, double state), input/output metering in the processor.
- **Meter paint cost** 5.2 → 0.79 ms per refresh: static layer cached at display density (`Source/UI/ArcWell.h`);
  wells and readouts repaint only when a shown value changes.

## Findings that were not bugs (confirmed by a second route)

- First REAPER run: every random-state render was exact silence and later the bridge hung. Reproduced offline
  (`dlc_render`, same values: loud output) and in a fresh REAPER instance (same state: audible). The hang was a
  hidden "file exists" dialog from a manual `render` call reusing a filename. The re-run passed.
- First REAPER run: "Fast Lookahead NOT SHOWN". A direct probe showed the editor updating within 400 ms
  (0.384 % changed pixels); the clean re-run detected it.

- VST3 Dark run: "Mix NOT SHOWN", then on a visual-only re-run every parameter "not shown", with captures
  byte-for-byte identical. Traced to the test setup, not the plugin: JUCE's VST3 wrapper applies a host
  parameter set from the controller only while `vst3IsPlaying` is false, and updates that flag from each
  processed block. The hidden REAPER instance has no audio device, so after an offline render it never
  processes again and the flag can stay "playing"; host changes then wait for a block that never comes and the
  editor shows stale values. Probes: Cyber updated after a render in one session and both Cyber and Dark did not
  in another; the AU (no such latch) passed. With an audio device REAPER keeps processing and the flag clears.
  The visual sweep therefore runs in process for all four looks (plugin tests), where it passes.

## Not done / needs the user

- Listening on music in a DAW, in each mode.
- pluginval (needs a download), Pro Tools/AAX (no SDK), Logic (not installed).
- GoodLookinUI's design inspector is compiled out; a developer build option (as in Harmonic Compressor) would let
  the knob design be edited live.
- The REAPER test instance shares your REAPER resource folder (REAPER 7.80 ignores `-cfgfile` on macOS); the
  bridge loader is removed on quit and your `__startup.lua` state was restored (none existed).
