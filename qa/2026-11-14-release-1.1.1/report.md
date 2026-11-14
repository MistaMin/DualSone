# DualSone 1.1.1 release checks (2026-11-14)

Binaries: universal (arm64 + x86_64), macOS 11.0, built on the release Mac from the 1.1.1 source (JUCE 91ad83a,
GoodLookinUI 54ad798, same as 1.1.0). Signed with Developer ID (hardened runtime, timestamp); AAX also PACE Eden,
wrap config 6E848CB0-D570-11F1-804C-005056928F3B, signing only. Shipped as one signed installer,
`DualSone-1.1.1-macos.pkg` (non-relocatable bundles, postinstall refreshes the AU registry), as 1.1.0.
Notarisation: Accepted, 0 issues (e7cc7441-036d-4ec6-9bc8-a47d6bb79095); stapled; `spctl` accepts it as
Notarized Developer ID. SHA-256 7b28a13ef8d8d100cc047ade3f611fae43e0f0afd4fe06ced653f6514cbebe9d, 22296352 bytes.

| Check | Status | Detail |
|---|---|---|
| Signing pre-flight | PASS | both Developer ID identities, AC_NOTARY, wraptool 6.0.1, iLok |
| Formats, versions | PASS | VST3, AU, CLAP, LV2, AAX, Standalone built; all 1.1.1; every slice minos 11.0 |
| ctest (core, plugin) | PASS | 2/2, release build |
| Codesign (all), PACE verify (AAX) | PASS | |
| Installer | PASS | `installer -pkg` on this Mac: installed 1.1.1, every installed bundle verifies |
| auval arm64 / x86_64 (installed, signed) | PASS | Component Version 1.1.1 (0x10101), 0 warnings |
| OpenGrid9 AU (installed, signed) | PASS | every headless check |
| OpenGrid9 VST3 (installed, signed) | PASS* | every check except state: see below |
| Editor checks in a host | SKIPPED | OpenGrid9 runs headless; the in-process sweep in ctest covers every control in all four looks |
| CLAP, LV2, AAX in a host | SKIPPED | as 1.1.0 (OpenGrid9 cannot host CLAP; no LV2/Pro Tools run) |
| Windows, Linux | SKIPPED | macOS-only release, as 1.0.0 and 1.1.0 |
| Manual | PASS | four editor screenshots refreshed (new Autogain/Delta row), PDF rebuilt |
| Copyright audit | PASS | no first-party line names another holder |

*The VST3 state check reports Threshold, Output, Input, Slow Ratio, Fast Crest and Fast Ratio moved after reopen
(e.g. Threshold 0.87 -> 0.875). These are the whole-step controls: the plugin rounds them to the nearest step
on load, while JUCE's VST3 wrapper reports no step to the host, so the harness does not snap them before
comparing. AU (which reports the step) passes the same check. Same finding and assessment as
`qa/2026-11-14-autogain-og9/report.md`.
