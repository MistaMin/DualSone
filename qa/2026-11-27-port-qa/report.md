# DualSone on OpenPluginSDK: QA report (2026-11-27)

```text
Scope:  19 parameters and 14 behaviour items (ledger.md): all verified except live editor control in Pro Tools (FAIL)
        and on-screen measurements (not asked for)
Builds: Release, VST3 AU CLAP LV2 AAX, universal (arm64, x86_64), macOS 11.0, ad hoc signed;
        branch openplugin-port, uncommitted
```

Machine: Apple M1 Max, macOS 15.7.5, load average 40-130 (other sessions). The 1.1.1 release's VST3, AU and LV2
were moved aside for the host tests and put back afterwards with RESTORE.sh (release signature checked); the owner
moved its CLAP aside for the CLAP run, and RESTORE.sh (with the owner's password) puts it back.

## Checks

| Check | Result | Evidence |
|---|---|---|
| OpenPlugin full tier (lint, clippy, release tests, soak, fuzz, bench) | PASS | run before this report; `cargo test --release` again after the last change: all pass |
| Text audit: every look, closed / 3D / 2D: no overlap, nothing outside the window, nothing under 8 pt, key labels inside their keys | PASS after fixes (below) | `src/ui/mod.rs` `text_is_whole_apart_and_readable`; it fails on a 22-point view key (7.6 pt), on an off-grid label size and on labels too big for their keys |
| Column fill against the polygon | PASS | `src/ui/waterfall.rs` |
| Value display rules (3 digits, whole steps, no 0.x) | PASS | `display-table.md` |
| Identity of the built bundles against the 1.1.1 release | PASS apart from the known differences below | `identity/compare.md` |
| auval | PASS: AU VALIDATION SUCCEEDED, no warnings | `auval.log` |
| pluginval 1.0.4, strictness 10, VST3 and AU (installed) | PASS, both | `pluginval/` |
| clap-validator | SKIPPED: not installed | |
| AAX Validator 2024.6 (describe, parameters, random traversal, page table load and automation list, load/unload) on the PACE-signed AAX | PASS, all 6. One warning from describe: "Algorithm context contains gaps between registered fields. This may be a problem on older hosts" (the SDK AAX shell's context layout) | `aax-validator/aaxval_summary.txt` |
| REAPER suite, VST3 | PASS all 8: loads, finite, deterministic (-240 dB), editor opens, every parameter changes the sound, every parameter shown in the GUI, state survives save and reopen, editor reopens (5 cycles) | `reaper-vst3/report.md` |
| REAPER instance stayed hidden | NOT VERIFIED. VST3 run: found on screen after the run (01:12), the skill's hider had exited; instance stopped. CLAP run, with a watchdog restarting the hider: the hider exited 7 times and REAPER was briefly visible at 7 moments in 90 s | `reaper-clap/watchdog.log` |
| OpenGrid9, VST3 | PASS: loads, finite, deterministic, every parameter, state | `opengrid9-vst3/report.md` |
| OpenGrid9, AU | PASS except state: FAIL as the skill expects for whole-step parameters (the bridge sets off-grid values, the AU has no step count to tell it, the plugin stores the whole step). Stable over two save/reopen cycles | `opengrid9-au/report.md`, `opengrid9-au-state/double-reopen.txt` |
| OpenGrid9, LV2 | loads, finite, state PASS; deterministic render FAIL (-42.7 dB), so the parameter checks were skipped. Same as the released 1.1.1 LV2 (-42.4 dB) | `opengrid9-lv2/report.md` |
| REAPER suite, CLAP | PASS all 8 (as VST3; five slow/fast time parameters CONDITIONAL in random state 1, a pass) | `reaper-clap/report.md` |
| Pro Tools 2025.10 (AAX, PACE-signed) | **FAIL**: scan, PACE check, insert, editor, levels, bypass and save/reopen PASS; a knob moved in the editor changes the editor and the saved session but not the audio while live (Output +8/0/+5 dB all played +1 dB) | `protools/report.md` |
| On-screen GPU / CPU of the editor | SKIPPED: hidden-window rule; not asked for | |
| Listening | SKIPPED: needs a person | |

## Known differences from the 1.1.1 release (identity/compare.md)

- VST3: the shell's bypass parameter id; sub-category "Fx|Dynamics"; class flags 1 (distributable); choices' plain
  range (JUCE 0..1, the SDK the index: hosts automate normalized values, which agree).
- VST3 and CLAP: at exactly half-way between two choices the port picks the upper one, JUCE the even one (Detector
  at 0.5 is RMS here, LUFS in 1.1.1; Slow Window at 0.25 is 400 ms here, 200 ms in 1.1.1). Hosts send the exact
  step values, so this only touches automation drawn between steps.
- AU: the factory function's name, which hosts do not use.

## Exceptions

Unchanged from qa/2026-11-26-qa (each with its reason in `exceptions.txt`): `visual:Bypass`, `visual:Wet`,
`Fast On @ Fast Crest=0`. From the port report: the strict denormal fuzz is not kept (a denormal input passes
the 45 ms delay as in JUCE; every shell sets flush-to-zero). No new exceptions.

## Fixes made in this run

| Where | What and why | Evidence it now passes |
|---|---|---|
| `scripts/build.sh` | `--tail`: the shells report DualSone's tail (0) as JUCE did; auval warned "Tail Time not supported" | auval: Tail Time PASS, no warnings |
| `src/params.rs` | Toggles plain 0/1 in CLAP, which the SDK marks stepped, as JUCE's CLAP did (they were continuous) | scan: Slow On, Fast On, Autogain, Delta step count 1, as 1.1.1 |
| `src/ui/mod.rs` `neon_key` | Cyber keys drawn as the JUCE build's GoodLookinUI drew them: the SDK's key put its neon tube further in, so "PARALLEL" and "FAST-LED" ran into it | text audit; screenshot against 1.1.1 |
| `src/ui/mod.rs` | 3D/2D keys 24 points tall (JUCE: 22): their labels were 7.6 pt | text audit |
| `src/ui/mod.rs` `neon_key` | Cyber key labels at least 8 pt (the ON/OFF keys came to 7.7 in JUCE's formula) | text audit |
| `src/ui/mod.rs` | The open waterfall covers everything below the header: the sections' edges showed round its frame | screenshots |
| `src/ui/font.rs` | The SDK-switch style and the per-style size field removed (no SDK switch is drawn any more); test hooks for the audit | unit tests |

## Not done / needs the owner

- Put the 1.1.1 CLAP and AAX back: `~/Library/Audio/DualSone-1.1.1-moved-aside-2026-11-26/RESTORE.sh` in Terminal (password).
- Pro Tools: editor changes did not reach the audio live. Fixed in OpenPluginSDK #63 (07f97e1, `protools/report.md`),
  which also covers the AU shell's plain events; not re-tested in Pro Tools (owner's choice for 1.2.0).
- Readouts LOUDNESS, CREST and the PEAK numbers keep tenths: exempted by the owner on 2026-11-27 (ledger).
- The REAPER hider keeps exiting (`plugin-daw-test/scripts/hide_pid.swift` stops when it cannot find the process
  for a moment; 7 times in a 90 s run), so the test instance flashes on screen: a fix for the skill, not this repo.
- OpenGrid9 and LV2: find out why repeat renders differ (the SDK's LV2 shell resets on every activate; VST3 and AU
  repeat exactly in the same host, and JUCE's LV2 shows the same, so most likely OpenGrid9 does not re-activate LV2
  plugins between renders). Not confirmed.
- Commit approval; Windows and Standalone builds; THIRD_PARTY_LICENSES for the Rust build; listening.
