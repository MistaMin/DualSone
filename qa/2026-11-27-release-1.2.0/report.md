# DualSone 1.2.0 release checks (2026-11-27)

```text
Scope:  the port's ledger (qa/2026-11-27-port-qa/ledger.md), all verified except: live control in Pro Tools not
        re-tested on 1.2.0 (owner's choice), Windows and Linux not tried in a host, no listening test
Builds: macOS universal (arm64, x86_64), 11.0, VST3 AU CLAP LV2 AAX: package built from db3827d, binaries
        identical at fef9be9; abfbaf7 (the release commit) changes only the workflow, README and release notes
        since fef9be9. Windows x64 and Linux x86_64 VST3 CLAP LV2: GitHub Actions run 46052018368 on abfbaf7
SDK:    OpenPluginSDK 07f97e1 (merge of #63, plain parameter events in the host's space)
```

Owner's decisions (2026-11-27): version 1.2.0; macOS five formats plus Windows and Linux from GitHub Actions; no
Standalone; LOUDNESS, CREST and PEAK keep tenths (exempt); merge the SDK fix and commit the port as MistaMin;
push and open the pull request; Windows installer unsigned; release without re-testing Pro Tools live control.

## Checks

| Check | Result | Evidence |
|---|---|---|
| OpenPluginSDK #63: test of the fix, workspace tests, clippy, 20 CI checks | PASS | MistaMin/OpenPluginSDK#63 |
| Full tier (lint, clippy, `cargo test --release`, soak, fuzz, bench) on db3827d and on fef9be9 | PASS, both (commit tester) | |
| 2x paint-time test | PASS on the Mac at load ~40 (commit tester on db3827d, fef9be9, 3130e43); failed at load 62 to 220 (61.6, 63.0 ms, and 153.9 ms on abfbaf7, which changes no code); interleaved A/B against the previous SDK shows no regression. On GitHub runners it measures the runner (57.8, 79.6 ms) and is skipped there | `paint-ab.txt` |
| Same commit on every platform | macOS rebuilt at fef9be9: the five binaries are byte-identical to db3827d's, whose signed package ships (fef9be9 changes only the workflow and the release notes) | `binaries-fef9be9.sha256-prefix.txt` |
| Slices, minimum macOS, version | arm64 + x86_64, 11.0, 1.2.0 in all five bundles | |
| Developer ID signatures (VST3, AU, CLAP, LV2 dylib, AAX) and PACE (AAX) | PASS: `codesign --verify --deep --strict`, `wraptool verify` | `make_installer.log` |
| Installer: productsign, notarization, staple, Gatekeeper | PASS: Accepted, stapled, `spctl` "Notarized Developer ID"; sha256 4fad9074a55060b9f55b47a3d67c5a20698a4adb01c7a58fd18be59fadf3129b | `make_installer.log` |
| AppleDouble in the payload | `._` entries carry the `com.apple.provenance` attribute, which cannot be removed on macOS 15; OpenLimiter 1.0.3 and DualSone 1.1.1 packages have the same, and the 1.1.1 install left no `._` files on disk | |
| auval (signed AU, version 1.2.0 loaded) | PASS, no warnings | `auval.log` |
| pluginval 1.0.4, strictness 10, VST3 and AU (v1.2.0 loaded) | PASS, both | `pluginval/` |
| AAX Validator 2024.6 on the PACE-signed AAX (describe, parameters, random traversal, page table load and automation list, load/unload) | PASS, all 6; the describe warning as before ("Algorithm context contains gaps between registered fields", the SDK shell's context layout) | kept outside the repository |
| Windows (windows-2022): tests (all but the 2x paint test), no Visual C++ runtime imports, pluginval VST3, clap-validator, installer | PASS: tests ok; pluginval SUCCESS; clap-validator 44 run, 33 passed, 0 failed, 11 skipped; installer sha256 97a89709af712cd693da6953bbc94cf253a15b19b75d8adf6121f4bdc1e2eac5; not run on a Windows machine | run 46052018368 |
| Linux (ubuntu-22.04): tests (all but the 2x paint test), lv2_validate, pluginval VST3, clap-validator, tarball | PASS: tests ok; lv2_validate 0 errors in 99 files; pluginval SUCCESS; clap-validator 44 run, 34 passed, 0 failed, 10 skipped; needs GLIBC_2.34; tarball sha256 6b91cbbafea290f9753e89a5779fac103e59958c6b90c5d1d257ec238ac204f8 | run 46052018368 |
| Host suites (REAPER VST3 and CLAP, OpenGrid9 VST3 AU LV2), Pro Tools | on the port build before the SDK update: `qa/2026-11-27-port-qa/report.md` | |
| Pro Tools live control on 1.2.0 | SKIPPED (owner's choice; a Pro Tools not started by this session was open) | |
| Listening | SKIPPED: needs a person | |

## Not done / needs the owner

- Final approval: merge the pull request, tag v1.2.0, GitHub release, Release Binaries folder and `RELEASE-READY`,
  Plugin Manager upload (the owner runs the upload script; it asks for the hosting password).
- Put the machine's plug-ins back: the pre-fix test AAX is in `/Library/Application Support/Avid/Audio/Plug-Ins`
  and a pre-fix test CLAP in `~/Library/Audio/Plug-Ins/CLAP`. Either install 1.2.0 (and delete the test CLAP in
  the user folder) or run `~/Library/Audio/DualSone-1.1.1-moved-aside-2026-11-26/RESTORE.sh` for 1.1.1.
- Other plug-ins with parameters normalized in the shells need a rebuild on OpenPluginSDK 07f97e1 for Pro Tools
  live control: HarmonicCompressor, HybridEQ, OpenPreamp, OpenPreamp-adaa, TubeChannel.
