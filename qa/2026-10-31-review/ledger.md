# Scope ledger: Dual Loudness Comp, DSP engineering review + QA (2026-10-31, 67ea7cc)

Scope: the review asked for ("check our plugin with the DSP skill, then QA"), plus the feature rows 1-33 of
`../2026-10-31-qa/ledger.md`, rerun on this build. The audio plugin sources are unchanged since e7851a9
(this commit adds tests, a benchmark target and `dsp/`); the installed VST3 and AU match the build byte for byte.

Evidence keys: **core** / **plugin** = `dlc_core_tests` / `dlc_plugin_tests` (Release and Debug),
**ledger** = `dsp/evidence.json` claim, **auval**, **reaper** = hidden REAPER suite (`reaper-vst3/`, `reaper-au/`).

| # | Item | Evidence | Status |
|---|---|---|---|
| R1 | No allocation or free in the audio callback, with parameter changes and host bypass | plugin (new test, 0 in 400 blocks); ledger C1 | verified |
| R2 | Hostile block sizes (0, 1, odd, > 2048 scratch, changing) give bit-identical output | plugin (new test, 0 of 144000 differ); ledger C2 | verified |
| R3 | Reported latency equals impulse delay; bypass keeps it | core, plugin; ledger C3 | verified |
| R4 | Steady-tone distortion at the numerical floor once settled | `dsp_metrics thd`: THD -160 dB, THD+N -115 dB (fixture -111); ledger C4 | verified |
| R5 | Slow engine holds through a quiet passage (no pump-up); fast engine idle on steady tone | gain trace; ledger C5 | verified (design behaviour) |
| R6 | CPU and deadlines across 44.1-192 kHz, blocks 32-1024 | `bench_matrix`: 0.8-3.0 % of deadline, 0 misses; ledger C6 | verified (one machine, under load) |
| R7 | Malformed, truncated, foreign state rejected; registry round trip | plugin (new tests); ledger C8 | verified |
| R8 | Every parameter has a visible control in all four looks | plugin in-process sweep; ledger C9 | verified offscreen |
| R9 | No AI names or attribution, no user email, in files or history | `dsp_lint --history`: 0 findings; trailers stripped from all 8 earlier commits | verified (brand list SKIPPED: no blocked-terms file) |
| R10 | Release and Debug builds clean, all tests pass | 0 warnings; core 31/31, plugin 23/23 in both | verified |
| R11 | AU validation | auval: SUCCEEDED, 1 warning (Fast Ratio default read back a few ulps off) | verified with warning |
| R12 | Host: load, render, determinism, audio sweep, visual sweep, state, editor lifecycle (VST3 + AU) | reaper: 9/9 checks PASS in both formats; fast-engine parameters CONDITIONAL (act once the fast engine compresses) | verified (hidden REAPER) |
| R13 | Sound accepted by a listener | ledger C7 | needs the user |
