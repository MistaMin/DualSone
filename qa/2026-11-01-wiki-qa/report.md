# DualSone 1.1.0: wiki DSP engineering and QA (2026-11-01)

Scope: 15 rows (W1-W15): 12 verified, 1 partly verified (performance), 1 FAIL on the already published 1.0.0
manifest (build class flag), 1 needs the user (listening). Feature rows 1-33 rerun by tests and host suites.
Build: e7c5451 code, evidence 470dc65; universal Release 1.1.0 (arm64 + x86_64, macOS 11), unsigned, installed
in the user plugin folders. Not released.

| Check | Status | Detail |
|---|---|---|
| Core tests (Release, Debug) | PASS | 40/40 (9 new meter ballistics checks) |
| Plugin tests (Release, Debug) | PASS | 26/26 (new: value display, Input gain, 1.0.0 session load) |
| Build warnings | PASS | 0 |
| DSP ledger | PASS | 12 claims, 11 verified, 0 violations; listening open |
| dsp_lint (files + history) | PASS | 0 findings; brand list SKIPPED (no blocked-terms file) |
| Formats | PASS | VST3, AU, CLAP, LV2, AAX, Standalone |
| VST3 class IDs | PASS | 32 hex characters |
| auval arm64 / x86_64 | PASS | no warnings |
| REAPER AU (hidden) | PASS | 9/9 |
| REAPER CLAP (hidden) | PASS | 9/9 |
| REAPER VST3 (hidden) | PASS | 8/9 in the full run (Mix NOT SHOWN); Mix-only rerun PASS: known harness latch |
| Meter ballistics (headless) | PASS | VU 294.9 ms rise/fall, 1.11 % overshoot, calibration 0.05 dB, holds as ArcVu |
| Knob and value display | PASS | 36 texts at min/mid/max |
| Input and output section | PASS | Input gain added |
| Build class flag | FAIL | live 1.0.0 manifest lacks `build_class` (all OpenGrid manifests do) |
| pluginval / clap-validator | SKIPPED | not installed |
| LV2 / AAX in a host | SKIPPED | no LV2 suite; AAX needs a system install and Pro Tools |
| Standalone CPU old vs new | SKIPPED | in-process paint cost only |

Exceptions: unchanged (`../2026-10-31-qa/reaper-exceptions.txt`); none new.

Fixes made:
- `Source/Params.h`: Input parameter (appended); whole steps for dB/LUFS/ratios; three-digit display with s and
  µs; typed units parse. Found by the knob rules and DSP rule 11; proven by the new plugin tests.
- `Source/dsp/DualLoudnessCore.h`: `applyInputGain` (glide, bit-exact at 0 dB), used by the processor and the
  render tool. `Source/dsp/LevelMeter.h`, `README.md`: peak release wording (1.6 s time constant, as ArcVu).
- `Designs/DualLoudnessComp.csv`: Input knob, four across the Main section, checked in all four looks.

Needs the user: listening (1.1.0 sounds the same as 1.0.0 at Input 0 dB; 1.0.0 sessions snap to whole steps,
up to 0.5 dB / 0.5:1); whether to release 1.1.0 (with `build_class` in its manifest) and fix the live 1.0.0
manifest.
