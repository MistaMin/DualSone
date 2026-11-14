# DualSone 1.2.0 (commit c276917) - OpenGrid9 headless QA, 2026-11-14

Host: OpenGrid9 (headless, private runtime, own HOME). REAPER was not used or touched.
Build: Release, installed in /Library/Audio/Plug-Ins (VST3, Components, CLAP), byte-identical to build/ per the request (not re-verified here).
Evidence: this folder. Per-format: `opengrid9-vst3/`, `opengrid9-au/` (report.md/json, suite logs, wavs). `opengrid9-clap/` is empty (see CLAP).

## Verdict

| Format | Verdict |
|---|---|
| VST3 (OpenGrid9) | All checks PASS except "state survives save and reopen" = FAIL as reported by the suite. Assessed as a harness artefact (plugin snaps whole-step floats on load), not a plugin defect; evidence below. One intermittent determinism FAIL in 1 of 5 runs, see Suspicious. |
| AU (OpenGrid9) | PASS on every check that can run headless |
| CLAP | SKIPPED: the OpenGrid9 bridge cannot host CLAP |
| auval aufx Dsne OpGr | PASS ("AU VALIDATION SUCCEEDED") |
| ctest | PASS 2/2 (core 19.8 s, plugin 5.5 s) |

No DEAD or CONDITIONAL parameters in either format. Autogain and Delta changed the sound on the generated signal at default threshold, so no context lines were needed and none were added.

## VST3: `VST3: DualSone` (20 parameters)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | 20 parameters (incl. Autogain, Delta, host Bypass) |
| finite output | PASS | peak -5.6 dBFS |
| not silent | PASS | rms -16.6 dBFS |
| deterministic render | PASS (4 of 5 runs) | -240 dB; run 2 gave FAIL, -2.6 dB (see Suspicious) |
| editor opens | SKIPPED | headless, no window (no visual checks) |
| every parameter changes the sound | PASS | table below |
| every parameter is shown in the GUI | SKIPPED | visual sweep needs an editor window; not run. Parameter-to-GUI coverage is by construction in Source/Params.h and covered by dlc_plugin_tests (ctest), not by this host run |
| state survives save and reopen | FAIL (suite) / assessed harness artefact | Threshold 0.87->0.875, Output 0.61->0.604167, Slow Ratio 0.35->0.427414, Fast Crest 0.2->0.208333, Fast Ratio 0.57->0.557041, Input 0.05->0.0416667. Same list in 4 of 4 completed runs |
| editor reopens | SKIPPED | headless |

Why the state FAIL is not counted as a plugin bug (still reported as FAIL, not PASS):
- Every differing parameter is one with `wholeSteps(unit)` (dB, LUFS, :1), which Params.h:117 builds with `NormalisableRange(min, max, 1.0f)`. The plugin snaps to whole steps on load. Each change is within half a step (Threshold 35/40, Output 29/48, Input 2/48, Fast Crest 5/24; the two ratios are the same snap seen through the skew).
- The bridge only pre-snaps a set value when the host reports a step > 0. JUCE VST3 reports 0 for these floats, so the "before" value is the unsnapped one the host cached. Through AU the host reports the steps and the same check passes.
- Second route (`opengrid9-vst3/state-settle-check.txt`): set the same values, save and reopen twice. Values after reopen 1 equal values after reopen 2 for all 20 parameters (STABLE: True). So the saved state is stable; the only change is the one-time snap.
- Caveat: that second-route round trip had Autogain=0 and Delta=1 only. Autogain=1 surviving a reopen was not exercised separately (AU run: all parameters, including Autogain/Delta, passed with the suite's value pattern, which also leaves Autogain off). Loading a 1.1.0 session with both off was not tested (no old session file used).

### Parameter sweep (VST3, same result in all runs; value = level change of the render versus reference)

| # | Parameter | Context | Result | Delta |
|---|---|---|---|---|
| 0 | Detector | | ok | -25.6 dB |
| 1 | Mode | | ok | -25.2 dB |
| 2 | Threshold | | ok | -10.6 dB |
| 3 | Mix | | ok | -16.1 dB |
| 4 | Output | | ok | 17.8 dB |
| 5 | Slow On | | ok | -16.1 dB |
| 6 | Slow Ratio | | ok | -16.1 dB |
| 7 | Slow Attack | | ok | -19.9 dB |
| 8 | Slow Release | | ok | -78.7 dB |
| 9 | Slow Window | | ok | -2.7 dB |
| 10 | Fast On | @ Fast Crest=0 | ok | -23.8 dB |
| 11 | Fast Crest | | ok | -24.7 dB |
| 12 | Fast Ratio | | ok | -78.7 dB |
| 13 | Fast Attack | | ok | -78.7 dB |
| 14 | Fast Release | | ok | -78.7 dB |
| 15 | Fast Lookahead | | ok | -78.7 dB |
| 16 | Input | | ok | 17.3 dB |
| 17 | Autogain | | ok | -18.5 dB |
| 18 | Delta | | ok | -5.7 dB |
| 19 | Bypass (host) | | ok | -16.1 dB |

(Full numbers: `opengrid9-vst3/report.md`, `report.json`.)

## AU: `AU: DualSone` (19 parameters; the host Bypass is a VST3-only parameter)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | 19 parameters |
| finite output | PASS | peak -5.6 dBFS |
| not silent | PASS | rms -16.6 dBFS |
| deterministic render | PASS | -240 dB |
| editor opens | SKIPPED | headless |
| every parameter changes the sound | PASS | all 19 ok, incl. Autogain and Delta (no DEAD, no CONDITIONAL) |
| every parameter is shown in the GUI | SKIPPED | no window |
| state survives save and reopen | PASS | AU reports step sizes, so the bridge pre-snaps the values |
| editor reopens | SKIPPED | headless |

Per-parameter table: `opengrid9-au/report.md`.

## CLAP: SKIPPED

`og9_bridge.lua` resolves only `VST3:`, `AU:` and `LV2:` names (TYPE_BY_PREFIX), so a `CLAP:` plugin cannot be added to a track. Nothing was run; `opengrid9-clap/` is empty. The CLAP bundle was not exercised by any check (no clap-validator run either; it was not requested).

## Other validators and tests

- `auval -v aufx Dsne OpGr`: PASS, "AU VALIDATION SUCCEEDED" (`auval.txt`).
- `ctest --test-dir build`: 2/2 passed, 100% (`ctest.txt`).

## Exceptions (`exceptions.txt`, from qa/2026-10-31-qa/reaper-exceptions.txt)

- `visual:Bypass`: JUCE VST3 host-bypass parameter, a host control. Only matters for a visual sweep; no visual sweep ran here.
- `visual:Wet`: REAPER's per-FX wet knob. Not a plugin parameter and not present in OpenGrid9; kept for parity, unused.
- `visual:Delta` REMOVED (it excused REAPER's per-FX delta solo; the plugin now has its own Delta). Delta and Autogain are not excused for audio or visual.
- `Fast On @ Fast Crest=0`: a context line, not an exception (the fast engine is idle on the generated signal at defaults).
- NEW exceptions: none. No audio exception of any kind.

## Procedure notes and harness problems (none are plugin failures)

1. Name: OpenGrid9 lists the plugin as `DualSone`, not `DualSone (OpenGrid)` (that suffix is REAPER's). Used `VST3: DualSone`, `AU: DualSone`.
2. OpenGrid9's own scan at launch did not index DualSone (VST3 and AU both reported scan-result=1 and `add_fx` failed with "has not scanned"). Running `ardour-vst3-scanner -f` and `ardour-au-scanner -f aufx Dsne OpGr` from the private runtime against each run's own QA HOME (inside this folder) found the plugin immediately, after which launch worked. The same happened to other OpenGrid builds (ArcVu, Blue Channel, OpenPreamp, RadarVU ...), so it is probably the in-app scan, not DualSone. Not investigated further.
3. The shared skill script `reaper_qa.py` renders 0.01 s for the state-sync "flush" and the OpenGrid9 bridge produces no file for so short a render (FileNotFoundError, attempt 1, `suite-attempt1-harness-flush-crash.log`). I ran a copy of the skill scripts in the session scratchpad with the flush render lengthened to 0.25 s; the skill itself was not edited, and the plugin source was not touched. Worth fixing in the skill.
4. Suite attempts: 1 harness crash (above), 2 (determinism FAIL), 3, 4, 5 (determinism PASS). `report.md` in `opengrid9-vst3/` is from the last run; `report-attempt2.md` and `report-attempt4.md` are kept.

## Suspicious / open items

- Intermittent determinism FAIL (VST3 run 2 only: two identical renders differed by -2.6 dB; AU and the other four VST3 runs: -240 dB). Not reproduced, cause unknown. Candidates: the plugin's new state (Autogain K-weighted loudness measurement, 2 s readouts) not fully reset between renders on first use after launch, or host/generator warm-up (run 2 was the first suite right after a fresh launch following a crashed run). Because it was the first full run after the harness crash recovery, I cannot separate the two. Worth a targeted repeat with Autogain on (the suite leaves Autogain off in the determinism check, so the new path is not covered by that check anyway).
- The audio sweep for Slow Release, Fast Ratio, Fast Attack, Fast Release and Fast Lookahead passes only at about -78.7 dB difference, i.e. effectively near the detection floor. It satisfies the suite's rule, but it means those controls had little measurable effect on the generated signal (the fast engine is mostly idle; Slow Release matters only after a gain change). Same as in previous QA; not new.
- The suite does not check the actual Autogain behaviour (loudness match, ~0.4 s onset, unity with nothing compressed) or the Delta null (dry minus compressed, silent below threshold, Input given back under Autogain). "Changes the sound" is all that was verified for them. Those are covered, if at all, by dlc_core_tests in ctest. No headless host check of the loudness match was done.
- Not tested: loading a 1.1.0 session (params default off), editor/GUI of any kind (LOUDNESS/CREST 2 s readouts are display-only and unverified here), the LV2 build (`/Library/Audio/Plug-Ins/LV2/DualSone.lv2` is present and was scanned, but it is outside this release's list and was not tested).

## Processes

All OpenGrid9 instances started for this run were quit (`og9_qa.py quit`). Two OpenGrid9 processes were still running at the end (`opengrid9-lua`, a Python driver using `og9_qa_private2.py` for HarmonicCompressor under `/private/tmp/.../-Volumes-Developer-OpenGrid-HarmonicCompressor/...`); they belong to a different session and were not touched. REAPER was never started or touched.
