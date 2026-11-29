# DualSone 1.2.1 release checks (2026-11-29)

```text
Scope:  one change for users: on macOS a control's hover highlight clears when the pointer leaves the editor
        (OpenPluginSDK #65). Sound, parameters and state are 1.2.0's. Not verified: the hover fix by hand in a
        host, Pro Tools live control (owner skipped it again), Windows and Linux in a host, listening
Builds: release commit 5fb39b8 on every platform. macOS universal (arm64, x86_64), 11.0, VST3 AU CLAP LV2 AAX,
        built from clean worktrees of 5fb39b8 and OpenPluginSDK 247999b. Windows x64 and Linux x86_64 VST3 CLAP
        LV2: GitHub Actions run 46210067280 on 5fb39b8
SDK:    OpenPluginSDK 247999b (#64: the conformance kit's output bound is advisory; #65: macOS editor hover clears
        on pointer exit, an Audio Unit effect's sidechain element from the start, which DualSone, with no
        sidechain, does not use)
```

Owner's decisions (2026-11-29): version 1.2.1; same choices as 1.2.0 (macOS five formats, Windows installer and
Linux archive from GitHub Actions, no Standalone, Windows installer unsigned, LOUDNESS, CREST and PEAK keep tenths);
commit, push, pull request and signing before the final approval; Pro Tools test skipped again.

## Checks

| Check | Result | Evidence |
|---|---|---|
| Full tier (lint, clippy, `cargo test --release` with the 2x paint test, soak, fuzz, bench) on 5fb39b8 | PASS, 6 of 6 (commit tester) | |
| Full tier on the working tree with the new pin, before the commit | PASS apart from the 2x paint test at load 77 to 134 (58.1 ms against 33 ms); the editor tests then passed twice at load 135 to 139 | |
| Plugin code | unchanged since 1.2.0 apart from the version; DualSone's editor already treats a move to (-1, -1) as no hover, which is what the SDK now sends on pointer exit | `src/ui/mod.rs` `mouse_move` |
| Slices, minimum macOS, version | arm64 + x86_64, 11.0, 1.2.1 in all five bundles | |
| Developer ID signatures (VST3, AU, CLAP, LV2 dylib, AAX) and PACE (AAX) | PASS: `codesign --verify --deep --strict`, `wraptool verify` | `make_installer.log`, `binaries-5fb39b8.sha256` |
| Installer: productsign, notarization, staple, Gatekeeper | PASS: Accepted, stapled, `spctl` "Notarized Developer ID"; sha256 392488d5338b6612b7c07842c3726dc55f6154a8b34092a0f3d04179e779dc53 | `make_installer.log` |
| auval (signed AU, version 1.2.1 loaded from the user folder, then removed) | PASS, no warnings | `auval.log` |
| pluginval 1.0.4, strictness 10, VST3 and AU (signed bundles) | PASS, both | `pluginval/` |
| AAX Validator 2024.6 on the PACE-signed AAX | PASS, all 6; the describe warning as in 1.2.0 ("Algorithm context contains gaps between registered fields") | kept outside the repository |
| Manual PDF | built from 5fb39b8, "DualSone 1.2.1 User Manual", 10 pages; first page looked at | |
| Windows (windows-2022): tests (all but the 2x paint test), no Visual C++ runtime imports, pluginval VST3, clap-validator, installer | PASS: tests ok; pluginval SUCCESS; clap-validator 44 run, 33 passed, 0 failed, 11 skipped; installer sha256 17829a2cb720c7713829427e44cb697ed68a8cf79d46f1edda9836e3645ecf81; not run on a Windows machine | run 46210067280 |
| Linux (ubuntu-22.04): tests (all but the 2x paint test), lv2_validate, pluginval VST3, clap-validator, tarball | PASS: tests ok; lv2_validate 0 errors in 99 files; pluginval SUCCESS; clap-validator 44 run, 34 passed, 0 failed, 10 skipped; needs GLIBC_2.34; tarball sha256 5e8ff7dfd7f2a3c0400a1f43ea1a3e2a97acb072fc6603dc628f0123e9546991, no `._` or `.DS_Store` files | run 46210067280 |
| Host suites (REAPER, OpenGrid9), Pro Tools | not re-run for 1.2.1; 1.2.0's evidence is in `qa/2026-11-27-port-qa/` | |
| Hover fix in a host | SKIPPED: needs a pointer moved out of a visible editor | |
| Pro Tools live control | SKIPPED (owner's choice) | |
| Listening | SKIPPED: needs a person | |

## Not done / needs the owner

- Final approval: merge the pull request, tag v1.2.1, GitHub release, Release Binaries folder and `RELEASE-READY`,
  Plugin Manager upload (the owner runs the upload script; it asks for the hosting password).
