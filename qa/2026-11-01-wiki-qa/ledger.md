# Scope ledger: DualSone 1.1.0, wiki DSP engineering + QA (2026-11-01)

Scope: the DSP Engineering Wiki's `plugin-dsp-engineering` and `plugin-qa` run on DualSone, including the rules
added since 1.0.0 (DSP rules 11 and 12; QA meter ballistics, knob and value display, input and output section,
build class flag). Feature rows 1-33 of `../2026-10-31-qa/ledger.md` still apply and were rerun by the tests and
host suites below. Build: e7c5451 (code), universal Release, version 1.1.0, installed to the user plugin folders.

| # | Item | Evidence | Status |
|---|---|---|---|
| W1 | Input and output section: levels, gain or trim, routing (DSP rule 11, QA "Input and output section") | New Input gain (-24 to +24 dB) beside Threshold, Mix, Output; INPUT/OUTPUT meters; gain ledger rows; plugin test "Input gain" (x2 exact, no click, bypass untouched) | verified (was FAIL: no input gain) |
| W2 | Meters use the reference ballistics (DSP rule 12, QA meter checks 1-9) | Standard named in `dsp/gain-ledger.md`; core tests: calibration 0.05 dB, rise 294.9 ms, overshoot 1.11 %, fall 294.9 ms, rate/block independent, peak hold, PEAK hold, silence, over-full-scale; ledger C10 | verified (headless; GUI drawing not measured) |
| W3 | Numeric readout behaviour | Asked; the user chose "keep as is" (PEAK 5 s hold, loudness/crest/GR live) | recorded |
| W4 | Knob rule 1: three digits at most | Was FAIL (`5000 ms`, `10000 ms`, `1000 ms`); now seconds above 1000 ms; plugin test at min/mid/max of every control | verified |
| W5 | Knob rule 2: whole steps for ratios, thresholds, gain | Was FAIL (continuous); now 1 dB / 1:1 steps on Threshold, Input, Output, Crest, ratios; 1.0.0 sessions snap to the nearest step (test) | verified |
| W6 | Knob rule 3: no 0.x values | Was FAIL (`0.00 dB`, `0.00 %`, `0.50 ms`); now whole numbers and `500 µs` (the user's choice) | verified |
| W7 | Compatibility with 1.0.0 sessions | Parameter appended at the end; same ranges and skews; test loads a 1.0.0-style state: Input 0 dB, threshold -17.6 -> -18 | verified |
| W8 | VST3 class IDs are 32 hex characters | moduleinfo.json: ABCDEF019182FAEB4F70477244736E65, ABCDEF011234ABCD4F70477244736E65 | verified |
| W9 | Build class flag on release manifests | Live 1.0.0 manifest has `min_os` 11.0 but no `build_class` (no OpenGrid manifest has it yet) | FAIL for 1.0.0; add `"build_class": "modern"` in the next release |
| W10 | Tests, Release and Debug | core 40/40, plugin 26/26 in both; 0 warnings | verified |
| W11 | auval arm64 and x86_64 | both SUCCEEDED; the 1.0.0 Fast Ratio warning is gone (whole steps read back exactly) | verified |
| W12 | Host suites VST3, AU, CLAP (hidden REAPER) | AU 9/9, CLAP 9/9; VST3 8/9 with "Mix not shown", which passed on a Mix-only rerun in a fresh instance (known VST3 harness latch, ADR-003; Mix also shows in AU, CLAP and all four looks in-process) | verified |
| W13 | pluginval, clap-validator | not installed | SKIPPED |
| W14 | Performance after the GUI change | in-process paint cost test passes; standalone old/new CPU comparison not run | partly verified |
| W15 | Sound accepted by a listener | ledger C7 | needs the user |
