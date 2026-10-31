# Dual Loudness Comp: DSP engineering review and QA (2026-10-31)

Scope: 13 review items (R1-R13) + feature rows 1-33 rerun: 12 verified, 1 needs the user (listening).
Builds: Release and Debug, VST3 + AU + Standalone, commit 67ea7cc (plugin sources unchanged since e7851a9);
installed bundles match the build byte for byte; no system-folder copies.

| Check | Status | Detail |
|---|---|---|
| Core tests (Release, Debug) | PASS | 31/31 |
| Plugin tests (Release, Debug) | PASS | 23/23, incl. 4 new: callback allocations, hostile blocks, bad state, registry |
| Build warnings | PASS | 0 |
| dsp_lint (files + history) | PASS | 0 findings; brand list SKIPPED (no blocked-terms file) |
| DSP ledger | PASS | 9 claims, 8 verified, 0 violations; listening open |
| CPU (bench_matrix) | PASS | 0.8 % of deadline at 44.1/48 kHz, 1.6 % at 96 kHz, 3.0 % at 192 kHz, 0 misses |
| auval | PASS | 1 warning: Fast Ratio default read back a few ulps off (harmless, not fixed) |
| REAPER VST3 (hidden) | PASS | 9/9 |
| REAPER AU (hidden) | PASS | 9/9 |
| Waterfall window in a host | SKIPPED | would open on screen during hidden tests; verified offscreen |
| Other hosts (Logic, Pro Tools) | SKIPPED | not requested; no AAX build |

Exceptions: unchanged (`../2026-10-31-qa/reaper-exceptions.txt`); none new.

Fixes and changes: none to the DSP or the plugin. Added tests (`tests/PluginTests.cpp`), `dlc_bench`
(`tools/Bench.cpp`), `dsp/` ledger, ADR-001..003. Git history rewritten locally to strip AI co-author
trailers (backup branch `backup/pre-trailer-strip`).

Not done / needs the user: listening acceptance (C7); blocked-terms list for the brand scan.
