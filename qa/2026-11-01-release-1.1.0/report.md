# DualSone 1.1.0 release checks (2026-11-01)

Binaries: universal (arm64 + x86_64), macOS 11.0, from e7c5451; signed copies in dist/1.1.0/signed (Developer ID,
hardened runtime, timestamp; AAX also PACE Eden, wrap config 6E848CB0-D570-11F1-804C-005056928F3B, signing only).
Zip notarised: Accepted, 0 issues. Manifest: schema 2, build_class modern, min_os 11.0 (matches LC_BUILD_VERSION).

| Check | Status | Detail |
|---|---|---|
| Formats, versions | PASS | VST3, AU, CLAP, LV2, AAX all 1.1.0 |
| Codesign (all), PACE verify (AAX) | PASS | |
| auval arm64 / x86_64 (signed) | PASS | no warnings |
| REAPER AU (signed) | PASS | 9/9 |
| REAPER VST3 (signed) | PASS* | 8/9 in the full run: Mix NOT SHOWN. Visual-only full sweep (no offline renders): 21/21 shown, Mix ok |
| REAPER CLAP (signed) | PASS* | 8/9 in the full run: Mix NOT SHOWN. Unsigned CLAP full run earlier today 9/9 |
| Notarisation | PASS | Accepted, 0 issues |
| LV2 / AAX in a host | SKIPPED | as 1.0.0 |

*Harness finding (not a plugin defect, reproduced three ways): the hidden REAPER instance has no audio device, so
after an offline render the plugin is not processed and host parameter changes that the VST3 and CLAP wrappers
deliver with the next processed block never reach the editor. Mix is the parameter whose last rendered value equals
its default, so it is the one the sweep catches. A visual-only CLAP sweep, with no processing at all, reports most
parameters NOT SHOWN for the same reason. Evidence that every control shows: AU 9/9, VST3 visual-only 21/21, the
in-process sweep (17 parameters x 4 looks) and the unsigned CLAP run.
