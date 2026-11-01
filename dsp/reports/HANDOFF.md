# Handoff: DualSone

Read first: README, manual, `dsp/reports/STATUS.md`, `dsp/decisions/`, this file.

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

Generated 2026-11-01 12:32 by dsp_ledger.py. Edit claims with `dsp_ledger.py claim set`, not here.

## Summary

```text
DualSone: 12 claim(s), 11 verified, 0 violation(s)
  fit       reproduces identification data           2 verified
  holdout   generalises to fresh signals             NOT STARTED
  compat    old sessions and parameters              2 verified
  runtime   realtime safety and stability            3 verified
  perf      speed and deadlines                      1 verified
  listening sound accepted by the owner              1 proposed
  host      works in the target DAWs and devices     NOT STARTED
  ui        controls and layouts                     3 verified
  release   shipped bytes match tested bytes         NOT STARTED
```

## Warnings

- I2: identity path is gone (/Volumes/Developer/Dev Projects/DualLoudnessComp/build/DualLoudnessComp_artefacts/Release/VST3/Dual Loudness Comp.vst3)
- I4: identity path is gone (/Volumes/Developer/Dev Projects/DualLoudnessComp/build/DualLoudnessComp_artefacts/Release/VST3/Dual Loudness Comp.vst3)
- C1: measured on uncommitted source (I6)
- C2: measured on uncommitted source (I6)
- C3: measured on uncommitted source (I6)
- C4: measured on uncommitted source (I6)
- C5: measured on uncommitted source (I6)
- C6: measured on uncommitted source (I6)
- C8: measured on uncommitted source (I6)
- C9: measured on uncommitted source (I6)
- C10: measured on uncommitted source (I6)
- C11: measured on uncommitted source (I6)
- C12: measured on uncommitted source (I6)

## Failing

None recorded.

## Open (not verified)

| Claim | Domain | Status | Owner | Why open / next |
|---|---|---|---|---|
| C7 Sound accepted by a named listener | listening | proposed | Marcos | engineering measurements do not cover this |

## All claims

| ID | Domain | Claim | Threshold | Result | Status | Identity | Raw | Limits |
|---|---|---|---|---|---|---|---|---|
| C1 | runtime | Zero allocations/frees in processBlock and processBlockBypassed, including parameter changes that resize windows | 0 | worst block 0 allocations/frees | verified | I6 | dsp/evidence/plugin_tests.txt | counts global operator new/delete only (not malloc from system libraries); 48 kHz only |
| C2 | runtime | Hostile block sizes (0, 1, 3, 7, 511, 2048, 2049, 4096) give bit-identical output to fixed 512 blocks | exact | 0 of 144000 samples differ | verified | I6 | dsp/evidence/plugin_tests.txt | one sample rate; one parameter state |
| C3 | runtime | Reported latency equals the impulse delay; bypass keeps it | 0.5 samples | 2160 samples at 48 kHz (45 ms), 1983 at 44.1 kHz; render path aligned to 0.0 samples | verified | I6 | dsp/evidence/core_tests.txt | host PDC behaviour checked in REAPER only |
| C4 | fit | Settled steady sine under 23 dB of compression: harmonics at the numerical floor, THD+N at the fixture floor | THD < -120 dB | THD -160.0 dB; THD+N -115.1 dB once settled (input fixture -111 dB) | verified | I6 | dsp/evidence/thd_1k.json | steady tone only; settling transient is gain motion, not harmonic distortion; music behaviour in qa/2026-10-31-music |
| C5 | fit | Slow engine holds gain through a passage 24 dB below programme (no pump-up), fast engine idle on steady tone | design: below the relative gate the gain is held | slow GR -20.7 dB at 2 s, holds -20.9 to -20.8 dB through the dip, fast GR at most 0.28 dB | verified | I6 | dsp/evidence/dynamics.json | trace read directly (dsp_metrics dynamics misreads a dip fixture) |
| C6 | perf | CPU under 1 % of real time at 44.1/48 kHz and 3 % at 192 kHz, no missed deadlines | 50 % of deadline | 0.8 %, 0.8 %, 0.8 %, 1.6 %, 3.0 % of block deadline; 0 misses | verified | I6 | dsp/evidence/bench-2026-11-01/summary.json | one Apple-silicon machine, load average 17-40 (upper bound); process CPU, not callback wall time; no DAW scheduling |
| C7 | listening | Sound accepted by a named listener | listening log |  | proposed |  |  | engineering measurements do not cover this |
| C8 | compat | Malformed, truncated or foreign state is rejected; parameter registry round-trips at ends, interior, defaults and every choice step | exact state kept; 1e-3 relative | threshold unchanged at -27.00 after 3 bad loads; 16/16 parameters round-trip | verified | I6 | dsp/evidence/plugin_tests.txt | no older released versions exist yet to migrate from |
| C9 | ui | Every parameter has a visible control that changes it, in all four looks | every parameter | all pass | verified | I6 | dsp/evidence/plugin_tests.txt | rendered offscreen, not interacted in a host; REAPER visual sweep unreliable for JUCE VST3 without an audio device (documented) |
| C10 | ui | VU, peak and PEAK meters follow the ArcVu reference ballistics (IEC 60268-17 / ANSI C16.5) | 0.2 dB; 300 ms +/-10 %; 1-1.5 %; as ArcVu | calibration 0.05 dB worst; rise 294.9 ms, overshoot 1.11 %, fall 294.9 ms; rate/block independent within 0.1 ms; peak hold 3 s then -8.69 dB in 1.6 s; PEAK hold 5 s; silence floor, no wrap | verified | I6 | dsp/evidence/core_tests.txt | meter code measured directly (same taps as the processor); GUI drawing not measured; readout behaviour kept live by the user's choice |
| C11 | ui | Every control shows at most three digits, whole steps for dB/LUFS/ratios, no 0.x text, and typed values parse back | OpenGrid QA knob rules 1-3 | all 36 texts pass (e.g. -18 LUFS, 2:1, 5.00 s, 500 us) | verified | I6 | dsp/evidence/plugin_tests.txt | texts from the parameter; GUI draws the same text |
| C12 | compat | Input gain is exact, click-free and outside host bypass; 1.0.0 sessions load with Input 0 dB and values snapped to whole steps | 1e-3 dB; 0.0014; 1e-6 | x2 within 0.00000 dB; largest step 0.00131 (limit 0.0014); bypass difference 0; input 0 dB, threshold -18 | verified | I6 | dsp/evidence/plugin_tests.txt | snapping changes 1.0.0 sessions by up to 0.5 dB / 0.5:1 on whole-step controls (the user's QA rule) |

## Identities

| ID | Name | Kind | sha256 | Commit | Dirty | Machine | Date | Stale |
|---|---|---|---|---|---|---|---|---|
| I1 | source | source | 0d256c9e723fb4ab | e7851a9b37 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-10-31 19:21 | YES |
| I2 | candidate | binary | 14bed1612663625f | e7851a9b37 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-10-31 19:21 | no |
| I3 | source | source | 45e2c07812a9c31e | e7851a9b37 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-10-31 19:24 | YES |
| I4 | candidate | binary | 14bed1612663625f | e7851a9b37 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-10-31 19:24 | no |
| I5 | source | source | c16167abcdcbb42d | 98b2864566 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-11-01 12:29 | YES |
| I6 | dsp-code | data | ed25f164e3ee1b7f | e7c54514d1 | yes | macOS-15.7.5-arm64-arm-64bit-Mach-O arm64 | 2026-11-01 12:31 | no |

## Decision records

| File | Title | Status |
|---|---|---|
| ADR-001-digital-loudness-compressor-no-circuit-model.md | ADR-001: Digital loudness compressor, no circuit model | accepted |
| ADR-002-parameter-lookup-by-stringref-kept-on-the-audio-thread.md | ADR-002: Parameter lookup by StringRef kept on the audio thread | accepted |
| ADR-003-visual-sweep-runs-in-process-not-in-reaper.md | ADR-003: Visual sweep runs in-process, not in REAPER | accepted |

## What this report does not establish

- Fit versus generalisation: matching capture data is not a fresh full-chain holdout or a program-material match.
- Engineering versus listening: finite output and low error are not listener acceptance.
- Harness versus DAW: serial processor tests are not audio-device stability or instance capacity in every host.
- Rendered versus interacted UI: component screenshots do not prove native menu focus, placement or dismissal.
- Provenance versus sound: signing and notarisation establish distribution, not DSP quality.
- Implemented versus accepted: an experiment may remain in source while excluded from the normal plugin path.

## Next valid experiments

- C7 [listening]: engineering measurements do not cover this

Fill `templates/handoff.md` for the narrative sections, rules and ready prompt.
