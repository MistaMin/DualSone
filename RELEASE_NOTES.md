DualSone 1.2.0 is the same two-engine loudness compressor on a new engine (OpenPluginSDK, Rust), now also for
Windows and Linux.

- Same sound, controls and looks as 1.1.1. To hosts it is the same plugin: every format and parameter id is kept,
  and sessions saved with 1.0 to 1.1.1 open unchanged.
- New Windows (64-bit) and Linux (x86_64) downloads with VST3, CLAP and LV2.
- Fixes: bypass and Input gain no longer jump; Slow Window switches cleanly during playback; Autogain stays
  matched after Input moves; CREST and LOUDNESS read correctly after silence; a session's look is kept. The full
  list is in `CHANGELOG.md`.

## Requirements and formats

| Platform | Download | Formats |
|---|---|---|
| macOS 11 or later, Apple silicon and Intel (universal) | `DualSone-1.2.0-macos.pkg` | VST3, AU, CLAP, LV2, AAX |
| Windows 10 or later, 64-bit | `DualSone-1.2.0-windows-x64-setup.exe` | VST3, CLAP, LV2 |
| Linux x86_64, glibc 2.34 or later (Ubuntu 22.04 and later) | `DualSone-1.2.0-linux-x86_64.tar.gz` | VST3, CLAP, LV2 |

## Install

- **macOS:** open the installer and pick the formats. It is signed with Developer ID and notarized by Apple; the AAX
  is signed with PACE for Pro Tools. The manual and licences go to `/Library/Application Support/OpenGrid/DualSone`.
- **Windows:** run the installer (administrator rights). It installs to `Common Files\VST3`, `CLAP` and `LV2`. It
  is not code-signed, so Windows may warn before it runs.
- **Linux:** unpack the archive and copy `usr/lib/vst3`, `usr/lib/clap` and `usr/lib/lv2` to `~/.vst3`, `~/.clap`
  and `~/.lv2` (or to `/usr/lib`).

## Checks

- **Engine:** unit tests, the OpenPluginSDK conformance kit (realtime safety, stability, state, latency), soak
  and fuzz runs, and the previous engine's core checks; the output matches the previous engine within 0.01 dB per
  250 ms in five settings, and states saved by 1.0 to 1.1.1 load.
- **macOS formats:** auval; pluginval at strictness 10 (VST3 and AU); Avid's AAX Validator (describe, parameters,
  page tables, automation, load and unload).
- **Hosts, on a test build of the same code before its last SDK update:** a scripted host suite in REAPER (VST3
  and CLAP: loads, finite and repeatable output, every parameter changes the sound and has a control, state
  survives save and reopen, editor reopens); a headless host suite in OpenGrid9 (VST3, AU, LV2); Pro Tools
  2025.10 (scan and PACE check, insert, editor, levels, bypass, save and reopen). That build did not apply editor
  changes made in Pro Tools during playback; the SDK update fixes this and an SDK test proves the fix.
- **Windows and Linux** (built on GitHub Actions): the same unit and conformance tests (all but the editor's
  paint-time test, whose budget is set on the Mac), pluginval at strictness 10 (VST3), clap-validator (CLAP) and,
  on Linux, lv2_validate (LV2).

## Known limits

- No Standalone app, and no AAX for Windows.
- Live control in Pro Tools (a knob moved during playback) has not been re-tested on 1.2.0 itself.
- The Windows and Linux builds pass their tests and validators but have not been tried in a host, and the editor's
  drawing speed has not been measured on those systems. The Windows installer is not code-signed.
- No listening test was made on this build; its sound was checked by measurement against the previous engine.
- Automation drawn exactly half-way between two choices (Detector, Mode, Slow Window) picks the upper choice;
  1.1.1 picked the even one. Hosts send exact choice values, so normal use is not affected.
- In OpenGrid9, LV2 renders of the same audio differ slightly from one render to the next (-42.7 dB), as with
  1.1.1.

## Files

- `DualSone-1.2.0-macos.pkg` and `.sha256`: macOS installer
- `DualSone-1.2.0-windows-x64-setup.exe` and `.sha256`: Windows installer
- `DualSone-1.2.0-linux-x86_64.tar.gz` and `.sha256`: Linux archive
- `DualSone-User-Manual.pdf`: user manual
- `opengrid-manifest.json`: download index for the OpenGrid Plugin Manager
