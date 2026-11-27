# DualSone QA, 2026-11-26

Scope: the 2026-11-25 audit work (commits acd7d62, caf0370 on `autogain-fixes`) plus one uncommitted test change
(Debug skip of the frame budget, below). Scope ledger: `qa/2026-11-25-audit/ledger.md` (37 findings) and the DSP
evidence ledger `dsp/reports/STATUS.md` (33 claims, 31 verified, C6 measured, C7 listening open).
Autogain and Delta: present (added in 1.1.1), no question needed.

Builds: Release (`build-release`, universal arm64 + x86_64) and Debug (`build-debug`); formats built: AAX,
AU, CLAP, LV2, Standalone, VST3. Version string 1.1.1 (unchanged). Machine: Apple M1 Max, macOS 15.7.5, load 3.7-8.

Installed for host tests: the signed 1.1.1 release lives in /Library/Audio/Plug-Ins (all formats) and shadows the
user folders, so its VST3, AU and LV2 were moved aside (owner's choice), the test build installed in ~/Library,
and `lsof` confirmed REAPER loaded the test build. Afterwards the release copies were put back (signatures checked,
Team ZQYU67JUBH) and the test build removed. Restore script: `~/Library/Audio/DualSone-1.1.1-moved-aside-2026-11-26/RESTORE.sh`.

## Checks

| Check | Result | Evidence |
|---|---|---|
| Core suite (Release / Debug) | PASS 56 / PASS 56 | `ctest-release.txt`, `ctest-debug.txt` |
| Plugin suite (Release / Debug) | PASS 37 / PASS 36 + 1 SKIPPED (frame budget in Debug) | same |
| Tools suite (Release / Debug) | PASS 17 / PASS 17 | same |
| Debug assertions | 2, both expected: JUCE's `TemporaryFile` hint when the tools test writes into a locked folder on purpose | `build-debug/Testing/Temporary/LastTest.log` |
| auval (test build alone installed) | PASS, AU VALIDATION SUCCEEDED | `auval.log` |
| pluginval 1.0.4, strictness 10, VST3 by path | PASS (SUCCESS, fuzzing included) | `pluginval/pv-vst3.log` |
| VST3 class IDs | PASS: 2 classes, 32 hex each, identical to the 1.1.1 release | moduleinfo.json |
| REAPER suite, VST3 | PASS 9/9 | `reaper-vst3/report.md` |
| REAPER suite, AU | PASS 9/9 | `reaper-au/report.md` |
| OpenGrid9, VST3 | 6 PASS, state FAIL (known bridge limit, below), 2 SKIPPED (headless) | `opengrid9-vst3/report.md` |
| OpenGrid9, LV2 | loads PASS, deterministic render FAIL (pre-existing, below), parameter checks not meaningful (below) | `opengrid9-lv2/report.md`, `opengrid9-lv2-release-1.1.1/report.md` |
| REAPER suite, CLAP | SKIPPED: the root-owned 1.1.1 CLAP shadows the test build; moving it needs the owner's password | - |
| Pro Tools (AAX) | SKIPPED: needs PACE signing in the owner's terminal | - |
| On-screen GUI performance | SKIPPED: owner away, hidden-window rule; offscreen frame benchmark in the plugin suite instead | plugin suite |
| Screenshots looked at | REAPER editor capture (Modern): all controls, CREST dashes, LATENCY 45.0 ms, three-digit values | `reaper-vst3/editor_base_0.png` |
| Listening | SKIPPED: owner | - |

## Exceptions

- `visual:Bypass`, `visual:Wet` (host-provided), `Fast On @ Fast Crest=0` (context, not an excuse): unchanged
  from 2026-11-14 (`exceptions.txt`).
- NEW: the waterfall frame-budget check is skipped in Debug builds (`tests/PluginTests.cpp`, `#if JUCE_DEBUG`):
  unoptimised frame times say nothing about the product; Release still checks it (16.4 ms in budget, 3D at 2x
  35.7 ms). The Debug run prints its numbers (87.7 ms, 180.5 ms).

## Failures explained (not fixed)

- OpenGrid9 VST3 state check: Threshold, Output, Input, Slow Ratio, Fast Crest, Fast Ratio come back snapped to
  whole steps. JUCE's VST3 wrapper reports step 0, so the bridge sets in-between values the plugin snaps; the
  2026-11-14 run shows the same six values; REAPER's state check passes for VST3 and AU. Bridge limitation.
- OpenGrid9 LV2: two identical renders differ by -42.6 dB; the released 1.1.1 LV2 gives -42.4 dB in the same
  suite, so it is not a regression. Cause not established: most likely OpenGrid9 does not reset an LV2 plugin
  between offline bounces, so the leveller and autogain carry state into the second render (its VST3 renders
  repeat at -240 dB). Follow-up: test another stateful JUCE LV2 in OpenGrid9, and DualSone's LV2 in another host.
- OpenGrid9 LV2 lists only the host ports (Free Wheeling, Enabled): DualSone's 19 parameters are LV2 patch
  properties the bridge does not enumerate, so "every parameter changes the sound" there tested nothing.

## Needs the owner

- CLAP host test: run `sudo mv /Library/Audio/Plug-Ins/CLAP/DualSone.clap ~/Library/Audio/DualSone-1.1.1-moved-aside-2026-11-26/`
  and copy the test build's CLAP to `~/Library/Audio/Plug-Ins/CLAP/`, then the REAPER CLAP suite, then `RESTORE.sh`.
- Readouts: LOUDNESS, CREST, the GR numbers and the Autogain amount show tenths; the QA rule asks for whole numbers
  on readouts that change every frame unless the owner exempts them (LOUDNESS and CREST are 2 s windows).
- Commit authorship: the wiki convention is author `MistaMin` and no AI co-author trailer; acd7d62, caf0370 (and
  the earlier history) use `MARCOS <admin@opengrid.studio>` with a trailer. Unpushed.
- Listening (C7), Pro Tools AAX, a DAW offline bounce for the tail (finding #25).
