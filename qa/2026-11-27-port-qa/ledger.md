# DualSone on OpenPluginSDK: scope ledger (2026-11-27)

Scope sources: the requests in this branch's work ("port this plugin to the latest version of the OpenPluginSDK",
the same GUI in Rust, JUCE's own system fonts and no shipped font), the README and `docs/USER_MANUAL.md`, and the
JUCE 1.1.1 release as the reference for every behaviour. Autogain and Delta: in scope since 1.1.1 (owner's answer
recorded in qa/2026-11-25-audit). Windows and Standalone builds: out of scope for now (owner chose to delete the
JUCE tree on 2026-11-26 knowing they go with it).

Build under test: branch `openplugin-port`, uncommitted, Release, `scripts/build.sh` (VST3, AU, CLAP, LV2, AAX,
universal, ad hoc signed), installed in the user plug-in folders with the 1.1.1 release moved aside (owner's OK).

## Parameters (host list / sound / GUI)

| Parameter | In the host's list | Changes the sound | Control on the GUI |
|---|---|---|---|
| Detector, Mode, Threshold, Mix, Output, Slow On, Slow Ratio, Slow Attack, Slow Release, Slow Window, Fast On, Fast Crest, Input, Autogain, Delta | REAPER VST3; OpenGrid9 VST3, AU, LV2; scans of VST3, AU, CLAP | PASS (REAPER VST3, OpenGrid9 VST3 and AU) | PASS (REAPER visual sweep; `tests/editor.rs`: exactly one control each) |
| Fast Ratio, Fast Attack, Fast Lookahead | same | CONDITIONAL: act once the fast engine compresses (random state 2), counts as PASS | PASS |
| Fast On | same | PASS with Fast Crest 0 (existing exception: idle at defaults on the generated signal) | PASS |
| Bypass (format shell's) | VST3 (REAPER lists two: the shell's and REAPER's) | PASS | excused: host bypass, no editor control by design (existing exception) |

## Behaviour

| Item | Code | Evidence | Status |
|---|---|---|---|
| Sound equals the JUCE 1.1.1 build | `src/dsp/core.rs` | `tests/core.rs` `JUCE_LEVELS` (JUCE core output, 5 settings, within 0.01 dB per 250 ms); 55 of 56 JUCE core checks; null tests of 2026-11-26 | VERIFIED (harness) |
| Same plugin to hosts: ids, parameter ids, latency, sessions | `src/lib.rs`, `src/params.rs`, `src/state.rs` | `identity/compare.md` (scan of the release vs the port); `tests/identity.rs`, `tests/state_import.rs` | VERIFIED, known differences listed in the report |
| Latency 45 ms, tail 0 as JUCE reported | core; `scripts/build.sh --tail` | scans: 2160 samples both; auval Tail Time PASS | VERIFIED (fixed this run) |
| Four looks, the JUCE editor's layout and controls | `src/ui/` | screenshots of every look and both waterfall views, looked at; JUCE crops compared (Cyber, Modern, Matrix) | VERIFIED (rendered); interacted only through REAPER's suite |
| JUCE's system fonts, none shipped | `src/ui/font.rs` | font unit test; screenshots; bundle holds the font paths, no font data | VERIFIED |
| Text whole, apart, readable (>= 8 pt), key labels inside their keys | `src/ui/mod.rs`, `font.rs` | `text_is_whole_apart_and_readable` (every look, closed, 3D, 2D) | VERIFIED (new check, fixes below) |
| Waterfall 3D and 2D, over the controls | `src/ui/waterfall.rs`, `mod.rs` | screenshots; editor tests; column fill test; paint budget test | VERIFIED |
| Meters (ArcVu VU ballistics), readouts | `src/dsp/meter.rs`, `readout.rs` | `tests/core.rs`: calibration, rise, overshoot, fall, rate independence, peak hold, PEAK number, silence floor, readouts | VERIFIED (harness) |
| Input and output section | INPUT and OUTPUT wells, Input and Output knobs | screenshots | VERIFIED |
| Value display rules | `src/params.rs` | `display-table.md`: min / middle / max of every control | VERIFIED |
| Readouts LOUDNESS, CREST and PEAK keep tenths, as 1.1.1 | `src/dsp/readout.rs`, `src/ui/` | owner's answer 2026-11-27: "Keep tenths (exempt)" from the whole-number rule for fast readouts | EXEMPT (owner) |
| Session look, machine look | `src/ui/mod.rs` | `tests/editor.rs` | VERIFIED (harness) |
| Realtime safety, stability | | OpenPlugin full tier: lint, clippy, conformance, soak, fuzz, bench | VERIFIED |
| Editor paint speed | | `painting_at_2x_stays_inside_the_juce_builds_budget`; A/B with and without the fonts | VERIFIED in process; on screen SKIPPED |
| Formats | `scripts/build.sh` | VST3, AU validated and host-tested; CLAP host-tested (REAPER) and scanned; LV2 host-tested; AAX PACE-signed, AAX Validator PASS, Pro Tools: live editor changes do not reach the audio | FAIL (AAX live control) |
