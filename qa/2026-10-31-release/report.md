# DualSone 1.0.0 release checks (2026-10-31)

Binaries: universal (arm64 + x86_64), macOS 11.0 minimum, built from build/release, signed copies in
dist/1.0.0/signed (Developer ID, hardened runtime, timestamp; AAX additionally PACE Eden signed, wrap
config 6E848CB0-D570-11F1-804C-005056928F3B, signing only). Zip notarised by Apple: Accepted, 0 issues.

| Check | Status | Detail |
|---|---|---|
| Formats present | PASS | VST3, AU, CLAP, LV2, AAX, Standalone |
| Standalone icon | PASS | Resources/dualsone-icon.png (not in the zip by choice) |
| Codesign verify (all bundles) | PASS | strict, deep; LV2 binary signed |
| PACE wraptool verify (AAX) | PASS | signed, not wrapped (Signing Only) |
| auval arm64 / x86_64 | PASS | both SUCCEEDED (Fast Ratio default ulp warning) |
| REAPER VST3 (signed) | PASS | 9/9 |
| REAPER AU (signed) | PASS | 9/9 |
| REAPER CLAP (signed) | PASS | 9/9 |
| Notarisation | PASS | Accepted, 0 issues |
| LV2 in a host | SKIPPED | no LV2 host suite run |
| AAX in Pro Tools / AAX validator | SKIPPED | needs a system install (admin) and Pro Tools |
| Intel host run | SKIPPED | only auval under Rosetta |
