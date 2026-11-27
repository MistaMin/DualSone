# Handoff: DualSone

Read first: README, manual, `dsp/reports/STATUS.md`, `dsp/decisions/`, this file.

Since 2026-11-26 the plugin is the OpenPluginSDK port (`src/`); the JUCE tree this ledger cites (`Source/`,
`tests/*.cpp`, `tools/*.cpp`) is removed; it is in git history (commit caf0370 and earlier).

```text
Product / version / owners:
Source/tag, binary and dependency identities:
Behaviour contract / reference modes:
Stage diagram / gain ledger / routing:
Parameter schema / migrations / preset scope:
Realtime ownership / preparation / retirement:
Oversampling / latency / offline policy:
Capture, fitting, generated assets, measured domain:
Holdouts / runtime safety / performance results:
Listening decision / target DAWs and devices:
UI checks / screenshot provenance:
Formats / architectures / package and license inventory:
Signing / final checksum / publication verification:
Known limits / deferred work / reproduction commands:
```

## Rules the next engineer inherits
(No brands, no AI names, no threads, no sound-changing approximations, signing in the user's terminal,
nothing pushed unasked, reference material never in git. Add project-specific ones.)

## Open gaps (owner, next experiment, threshold)
| Gap | Owner | Next experiment | Acceptance threshold |
|---|---|---|---|

## Ready prompt for the next session
Short: which files to read, what the first task is, which rules apply, which commands rebuild and test.

## Email to the next engineer
Short unless the user asks for long: read the handoff and the status, then start with the first open gap.

---

# DualSone: DSP evidence status

Generated 2026-11-26 08:38 by dsp_ledger.py. Edit claims with `dsp_ledger.py claim set`, not here.

## Summary

```text
DualSone: 33 claim(s), 31 verified, 0 violation(s)
  fit       reproduces identification data           5 verified
  holdout   generalises to fresh signals             NOT STARTED
  compat    old sessions and parameters              3 verified
  runtime   realtime safety and stability            13 verified
  perf      speed and deadlines                      1 measured, 1 verified
  listening sound accepted by the owner              1 proposed
  host      works in the target DAWs and devices     2 verified
  ui        controls and layouts                     6 verified
  release   shipped bytes match tested bytes         1 verified
```

## Warnings

- I2: identity path is gone (/Volumes/Developer/Dev Projects/DualLoudnessComp/build/DualLoudnessComp_artefacts/Release/VST3/Dual Loudness Comp.vst3)
- I4: identity path is gone (/Volumes/Developer/Dev Projects/DualLoudnessComp/build/DualLoudnessComp_artefacts/Release/VST3/Dual Loudness Comp.vst3)
- I7: identity path is gone (/Users/marcosdeida/orca/workspaces/DualLoudnessComp/Autogain-for-DualSone-and-Delta-mode/Source)
- I8: identity path is gone (/Users/marcosdeida/orca/workspaces/DualLoudnessComp/Autogain-for-DualSone-and-Delta-mode/Source)
- C1: measured on uncommitted source (I11)
- C2: measured on uncommitted source (I11)
- C3: measured on uncommitted source (I11)
- C4: measured on uncommitted source (I11)
- C5: measured on uncommitted source (I11)
- C8: measured on uncommitted source (I11)
- C9: measured on uncommitted source (I11)
- C10: measured on uncommitted source (I11)
- C11: measured on uncommitted source (I11)
- C12: measured on uncommitted source (I11)
- C13: measured on uncommitted source (I11)
- C14: measured on uncommitted source (I11)
- C15: measured on uncommitted source (I11)
- C16: measured on uncommitted source (I11)
- C17: measured on uncommitted source (I11)
- C18: measured on uncommitted source (I11)
- C19: measured on uncommitted source (I11)
- C20: measured on uncommitted source (I11)
- C21: measured on uncommitted source (I11)
- C22: measured on uncommitted source (I11)
- C23: measured on uncommitted source (I11)
- C24: measured on uncommitted source (I11)
- C25: measured on uncommitted source (I11)
- C26: measured on uncommitted source (I11)
- C27: measured on uncommitted source (I11)
- C28: measured on uncommitted source (I11)
- C29: measured on uncommitted source (I11)
- C30: measured on uncommitted source (I11)
- C31: measured on uncommitted source (I11)
- C32: measured on uncommitted source (I11)
- C33: measured on uncommitted source (I11)

## Failing

None recorded.

## Open (not verified)

| Claim | Domain | Status | Owner | Why open / next |
|---|---|---|---|---|
| C6 CPU under 1 % of real time at 44.1/48 kHz and 3 % at 192 kHz, no missed deadlines | perf | measured |  | the 3 % at 192 kHz in the claim is not met (3.6 %); the baseline measures 3.4-3.5 % in the same run, so +2-4 % relative comes from the three Slow Window sums; load average 6-7; one Apple M1 Max; rerun on a quiet machine before release |
| C7 Sound accepted by a named listener | listening | proposed | Marcos | engineering measurements do not cover this |

## All claims

| ID | Domain | Claim | Threshold | Result | Status | Identity | Raw | Limits |
|---|---|---|---|---|---|---|---|---|
| C1 | runtime | Zero allocations/frees in processBlock and processBlockBypassed, including parameter changes that resize windows | 0 | worst block 0 allocations/frees | verified | I11 | dsp/evidence/plugin_tests.txt | counts global operator new/delete only (not malloc from system libraries); 48 kHz only |
| C2 | runtime | Hostile block sizes (0, 1, 3, 7, 511, 2048, 2049, 4096) give bit-identical output to fixed 512 blocks | exact | 0 of 144000 samples differ | verified | I11 | dsp/evidence/plugin_tests.txt | one sample rate; one parameter state |
| C3 | runtime | Reported latency equals the impulse delay; bypass keeps it | 0.5 samples | 2160 samples at 48 kHz (45 ms), 1983 at 44.1 kHz; render path aligned to 0.0 samples | verified | I11 | dsp/evidence/core_tests.txt | host PDC behaviour checked in REAPER only |
| C4 | fit | Settled steady sine under 23 dB of compression: harmonics at the numerical floor, THD+N at the fixture floor | THD < -120 dB | THD -160.0 dB; THD+N -115.1 dB once settled (input fixture -111 dB) | verified | I11 | dsp/evidence/core_tests.txt | steady tone only; settling transient is gain motion, not harmonic distortion; music behaviour in qa/2026-10-31-music |
| C5 | fit | Slow engine holds gain through a passage 24 dB below programme (no pump-up), fast engine idle on steady tone | design: below the relative gate the gain is held | slow GR -20.7 dB at 2 s, holds -20.9 to -20.8 dB through the dip, fast GR at most 0.28 dB | verified | I11 | dsp/evidence/core_tests.txt | trace read directly (dsp_metrics dynamics misreads a dip fixture) |
| C6 | perf | CPU under 1 % of real time at 44.1/48 kHz and 3 % at 192 kHz, no missed deadlines | 50 % of deadline | average 0.82-0.94 % at 44.1/48 kHz, 1.8-2.1 % at 96 kHz, 3.6-4.1 % at 192 kHz; worst block 7.5 % (44.1-96 kHz) and 30 % (192 kHz/32) of the deadline; 0 misses (32, 512, 4096 samples) | measured | I11 | qa/2026-11-25-audit/bench-steady.txt | the 3 % at 192 kHz in the claim is not met (3.6 %); the baseline measures 3.4-3.5 % in the same run, so +2-4 % relative comes from the three Slow Window sums; load average 6-7; one Apple M1 Max; rerun on a quiet machine before release |
| C7 | listening | Sound accepted by a named listener | listening log |  | proposed |  |  | engineering measurements do not cover this |
| C8 | compat | Malformed, truncated or foreign state is rejected; parameter registry round-trips at ends, interior, defaults and every choice step | exact state kept; 1e-3 relative | threshold unchanged at -27.00 after 3 bad loads; 19/19 parameters round-trip | verified | I11 | dsp/evidence/plugin_tests.txt | no older released versions exist yet to migrate from |
| C9 | ui | Every parameter has a visible control that changes it, in all four looks | every parameter | 19 controls, none overlapping; 19 parameters x 4 looks change the pixels | verified | I11 | dsp/evidence/plugin_tests.txt | rendered offscreen, not interacted in a host; REAPER visual sweep unreliable for JUCE VST3 without an audio device (documented) |
| C10 | ui | VU, peak and PEAK meters follow the ArcVu reference ballistics (IEC 60268-17 / ANSI C16.5) | 0.2 dB; 300 ms +/-10 %; 1-1.5 %; as ArcVu | calibration 0.05 dB worst; rise 294.9 ms, overshoot 1.11 %, fall 294.9 ms; rate/block independent within 0.1 ms; peak hold 3 s then -8.69 dB in 1.6 s; PEAK hold 5 s | verified | I11 | dsp/evidence/core_tests.txt | meter code measured directly (same taps as the processor); GUI drawing not measured; readout behaviour kept live by the user's choice |
| C11 | ui | Every control shows at most three digits, whole steps for dB/LUFS/ratios, no 0.x text, and typed values parse back | OpenGrid QA knob rules 1-3 | all float controls pass at minimum, middle and maximum (e.g. -20 LUFS, 3:1, 5.00 s) | verified | I11 | dsp/evidence/plugin_tests.txt | texts from the parameter; GUI draws the same text |
| C12 | compat | Input gain is exact, click-free and outside host bypass; 1.0.0 sessions load with Input 0 dB and values snapped to whole steps | 1e-3 dB; 0.0014; 1e-6 | x2 within 0.00000 dB; largest step 0.00131 (limit 0.0014); bypass difference 0; input 0 dB, threshold -18 | verified | I11 | dsp/evidence/plugin_tests.txt | snapping changes 1.0.0 sessions by up to 0.5 dB / 0.5:1 on whole-step controls (the user's QA rule) |
| C13 | fit | Autogain makes the output as loud as the input (before Input gain) in every mode, keeps the leveller's section contrast, holds in pauses and is bit-exact when nothing is compressed | 0.5 LU integrated; contrast change < 1 dB; 0 error uncompressed | parallel -0.02, series -0.02, fast-led +0.01, mix -0.00 LU; contrast changed by at most 0.43 dB, integrated within 0.18 LU; +12 dB Input -0.16 LU; pause 18.15 dB held; uncompressed max error 0 | verified | I11 | dsp/evidence/core_tests.txt | synthetic noise fixtures only; music behaviour not measured; follows a threshold change within 1 dB after 6 s |
| C14 | fit | Delta plays dry minus compressed: compressed + Delta nulls against the delayed input, Output and Autogain stay out, and with Autogain on it gives back the Input gain | null 1e-6; trim leak 0 | null 1.2e-07, trim leak 0; with Autogain error 3.3e-08 against delta x -10 dB; switching mid-stream largest sample step 0.0033 | verified | I11 | dsp/evidence/core_tests.txt | core level; host-level check only that Delta changes the sound |
| C15 | runtime | Switching Slow Window from 400 ms to 3 s mid-stream does not move the loudness of steady noise | 1 LU | largest move 0.03 LU (8.7 LU before the 2026-11-17 fix) | verified | I11 | dsp/evidence/core_tests.txt | steady signal; a window that grows during the first seconds of playback is entry-normalised as before |
| C16 | runtime | Leaving host bypass with Input gain set finds the leveller where it was: the detectors hear the Input gain through bypass, sample-exact through the 20 ms glide | 0.5 dB | slow GR -5.69 dB before bypass, -5.69 dB after; bypass output still the bit-exact delayed input | verified | I11 | dsp/evidence/plugin_tests.txt | hosts that bypass by not calling the plugin at all are outside this; short bypasses (0.1 to 1 s) checked with a scratch simulation only (0.00 dB difference), not in the suite |
| C17 | runtime | reset() starts from scratch: the next render is bit-identical to a fresh instance's, whatever was processed before | 0 samples differ | 0 samples differ (up to 8.5e-05 before the 2026-11-17 fix) | verified | I11 | dsp/evidence/core_tests.txt | core reset; the processor's display state (2 s readouts, mono delay, published meters) is reset too since 2026-11-25 (C25); the history and spectrum rings are not (single-producer/single-consumer) |
| C18 | runtime | Entering and leaving host bypass and moving Input with Output or Autogain set give no gain blast or drop | 0.05 dB from the intended 0 dB | 0.000 dB in all six (before: 23.1, 23.1, 11.3, 11.3, 9.6, 19.3 dB) | verified | I11 | dsp/evidence/plugin_tests.txt | 48 kHz, stereo; with compression see the crossfade claim |
| C19 | runtime | Host bypass while compressing is a crossfade: every sample's gain lies between the processed gain and 1 | 0.1 dB outside the interval | 0.000 dB outside the interval in all 16 | verified | I11 | dsp/evidence/core_tests.txt | core level, 48 kHz; the processor sets the same bypass flag |
| C20 | fit | With Autogain on, an Input move does not freeze the leveller and the level is matched again within seconds | within 1 LU from 3 s after the move, within 0.5 LU at 10 s | 1/2/3/4/6/8/10 s: +24->0 -9.2 -4.2 -0.9 +0.2 +0.1 +0.1 +0.1 LU; +18->0 -5.3 -1.6 +0.3 +0.2 +0.1 +0.0 +0.1; 0->+24 -1.3 -0.4 -0.1 0.0 0.0 0.0 0.0 (before: +24->0 -12.1 LU for 4 s then +4.2 at 10 s; 0->+24 -1.9 at 1 s) | verified | I11 | dsp/evidence/core_tests.txt | steady noise; the first ~2 s of +24->0 under 36 dB of compression hit the 24 dB make-up limit; for three times the longer of Slow Attack/Release after an Input move the make-up memory is 0.1 s (owner's choice: autogain is for checking), so it then also follows the leveller between sections (loud/quiet sections, Input 0->+6: contrast 10.2 dB instead of 6.8) |
| C21 | perf | Switching Slow Window costs no audio-block time: no missed deadline at 44.1-192 kHz with 32-512 sample blocks while the window is automated | 0 misses; worst block under 50 % of the deadline | 0 misses in all 16 cases (twice); worst block 1.4-4.9 % of the deadline at 44.1/48 kHz, 2.3-4.2 % at 96 kHz, 5.1-31.6 % at 192 kHz; one 54.8 % block at 192 kHz/32 during another session's validator run, 21-30 % in three reruns (before: 960 misses at 192 kHz/32, worst 2.2-3.1 ms = 1337 % of the deadline) | verified | I11 | qa/2026-11-25-audit/bench-window-automation.txt | one Apple M1 Max, load average 5-7; process wall time per block, no DAW scheduling |
| C22 | runtime | CREST is only measured once the slow detector has context: no reading after silence, hits still read | below 40 dB after silence; hits above 10 dB | largest crest 23.6 dB (about 190 dB before), smallest hit 19.9 dB | verified | I11 | dsp/evidence/core_tests.txt | synthetic signal |
| C23 | runtime | The running means rebuild their sums every window also when the plugin sets the settings every block | 1e-12 | error 7.3e-17 for both the fast boxes and the Slow Window sums (1e-3, the whole mean, before) | verified | I11 | dsp/evidence/core_tests.txt | adversarial input; with ordinary programme the old drift was -175 dB after one hour, below every gate (measured on the baseline) |
| C24 | runtime | The look is not shared mutable state: host state calls on another thread race with nothing in the editor | 0 ThreadSanitizer reports | 0 data races (before: 30 races and a SEGV in juce::ValueTree) | verified | I11 | qa/2026-11-25-audit/tsan.txt | one run; JUCE's own APVTS internals under concurrent replaceState are JUCE's contract |
| C25 | runtime | Processor boundaries: an empty or channel-less block changes no meter, extra channels are silenced, reset() equals a fresh instance (audio and published readings) | exact | GR -10.00 dB kept; extra channels silent; after reset audio and readings identical (before: GR reset to 0 by an empty block, loudness -8.61 vs -8.68 after reset) | verified | I11 | dsp/evidence/plugin_tests.txt | stereo processor; mono below |
| C26 | runtime | Mono layout: delayed exactly, compresses, meters, waterfall history, Autogain, Delta, bypass and reset | exact delay and bypass | exact delayed output below threshold, GR -10.9 dB, 800 history points, make-up 11.0 dB, delta audible, bypass exact, reset meters cleared | verified | I11 | dsp/evidence/plugin_tests.txt | no host run in mono |
| C27 | ui | Display: LOUDNESS unit follows the detector, CREST in silence shows dashes, LATENCY is right when the editor opens before prepareToPlay, the session keeps its look, the first 3D slice after reopening has no stale GR, an unknown accessible name changes nothing | as stated | units LUFS / dB; crest -100 (dashes); latency 45.0 ms; look recorded at open, follows a load, older sessions keep it; first slice 0.00 dB; mode unchanged by an unknown name | verified | I11 | dsp/evidence/plugin_tests.txt | rendered offscreen; the paused threshold repaint (2D) is checked by reading the code only |
| C28 | ui | Waterfall paints inside a 30 Hz frame at 960 x 520: both views at 1x and the 2D view at 2x, every look | 33 ms | worst 17.4-23.7 ms (before: 3D 1x 33-42 ms, 2D 2x 32-44 ms); 2D unchanged pixel for pixel, 3D line edges differ slightly (software-rendered slices, C29) | verified | I11 | dsp/evidence/plugin_tests.txt | one machine under load; on-screen frame rate in a host not measured |
| C29 | ui | The 3D waterfall paints at 2x (Retina) in about 35 ms, the budget the owner accepted | 45 ms guard; ~35 ms accepted by the owner (2026-11-25), 30 Hz budget 33 ms | 29.8-37.2 ms at 960 x 520 across the looks (124 ms before; 60 ms with CoreGraphics strokes) | verified | I11 | dsp/evidence/plugin_tests.txt | slices and wall drawn by JUCE's software rasteriser: line edges differ from CoreGraphics (more than 8/255 on 0.1 % of pixels); larger windows at 2x stay above 33 ms (89-95 ms at 1600 x 900); one machine under load |
| C30 | compat | Steady-state output is unchanged by the 2026-11-25 fixes | 0 samples differ at Input 0 dB | 0 samples differ in all 15 settings at Input 0 dB, every rate; with Input set at most -138.8 dB re peak (float rounding: Input now reaches the audio after the delay) | verified | I11 | qa/2026-11-25-audit/ab_null.txt | offline render path; plugin path covered by the suites |
| C31 | release | Offline tools never destroy or fake evidence: dlc_render validates against the registry and writes transactionally, stats/trace failures fail the run; collect_licenses.py removes only files it wrote; the manual groups Main correctly, reports empty tables and takes VERSION; report.py charts any track | every case | 17 of 17 pass (the baseline tools fail every one, and deleted an existing file on an unsupported extension) | verified | I11 | dsp/evidence/tools_tests.txt | Windows file replacement not run; build_win.bat not run |
| C32 | host | The AU passes Apple's validator | AU VALIDATION SUCCEEDED | AU VALIDATION SUCCEEDED | verified | I11 | qa/2026-11-26-qa/auval.log | validator only. The 2026-11-25 runs had the 1.1.1 release installed in /Library, which shadows ~/Library: they may have validated the release, so they are not counted |
| C33 | host | The plugin works in REAPER as VST3 and AU: loads, finite and audible output, repeatable renders, every parameter acts and is shown, state survives save and reopen, editor reopens | every suite check PASS | VST3 9/9 PASS, AU 9/9 PASS (repeat renders differ by -240 dB; 5 parameters CONDITIONAL: they act in a random state, the fast engine idles on the signal at defaults) | verified | I11 | qa/2026-11-26-qa/reaper-vst3/report.md | CLAP not run (the root-owned 1.1.1 CLAP in /Library shadows it; needs the owner's password); OpenGrid9: VST3 state FAIL on whole-step parameters (bridge limitation, same as 2026-11-14), LV2 renders not repeatable (-42.6 dB, same in 1.1.1, cause not established) |

## Identities

| ID | Name | Kind | sha256 | Commit | Dirty | Machine | Date | Stale |
|---|---|---|---|---|---|---|---|---|
| I1 | source | source | 0d256c9e723fb4ab | e7851a9b37 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-10-31 19:21 | YES |
| I2 | candidate | binary | 14bed1612663625f | e7851a9b37 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-10-31 19:21 | no |
| I3 | source | source | 45e2c07812a9c31e | e7851a9b37 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-10-31 19:24 | YES |
| I4 | candidate | binary | 14bed1612663625f | e7851a9b37 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-10-31 19:24 | no |
| I5 | source | source | c16167abcdcbb42d | 98b2864566 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-11-01 12:29 | YES |
| I6 | dsp-code | data | ed25f164e3ee1b7f | e7c54514d1 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-11-01 12:31 | YES |
| I7 | dsp-code | data | 897b0c991c9197ae | 990050e979 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-11-17 01:38 | YES |
| I8 | dsp-code | data | d3afbab33f5f3736 | 990050e979 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-11-17 11:56 | no |
| I9 | dsp-code | data | 58286543ed3df03d | 990050e979 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-11-25 02:03 | YES |
| I10 | dsp-code | data | 158958fe7e1def5b | 990050e979 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-11-25 10:57 | YES |
| I11 | dsp-code | data | 0c20c5bd5542b2d9 | 990050e979 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-11-25 11:07 | no |

## Decision records

| File | Title | Status |
|---|---|---|
| ADR-001-digital-loudness-compressor-no-circuit-model.md | ADR-001: Digital loudness compressor, no circuit model | accepted |
| ADR-002-parameter-lookup-by-stringref-kept-on-the-audio-thread.md | ADR-002: Parameter lookup by StringRef kept on the audio thread | accepted |
| ADR-003-visual-sweep-runs-in-process-not-in-reaper.md | ADR-003: Visual sweep runs in-process, not in REAPER | accepted |
| ADR-004-autogain-in-lu-dB-averaged.md | ADR-004: Autogain measured in LU, gain averaged in dB, memory half the time heard (up to 10 s) | accepted |

## What this report does not establish

- Fit versus generalisation: matching capture data is not a fresh full-chain holdout or a program-material match.
- Engineering versus listening: finite output and low error are not listener acceptance.
- Harness versus DAW: serial processor tests are not audio-device stability or instance capacity in every host.
- Rendered versus interacted UI: component screenshots do not prove native menu focus, placement or dismissal.
- Provenance versus sound: signing and notarisation establish distribution, not DSP quality.
- Implemented versus accepted: an experiment may remain in source while excluded from the normal plugin path.

## Next valid experiments

- C6 [perf]: the 3 % at 192 kHz in the claim is not met (3.6 %); the baseline measures 3.4-3.5 % in the same run, so +2-4 % relative comes from the three Slow Window sums; load average 6-7; one Apple M1 Max; rerun on a quiet machine before release
- C7 [listening]: engineering measurements do not cover this

Fill `templates/handoff.md` for the narrative sections, rules and ready prompt.
