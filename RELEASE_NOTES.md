DualSone 1.2.1 is a fix release of 1.2.0, the two-engine loudness compressor on OpenPluginSDK (Rust) for macOS,
Windows and Linux.

- Fixed (macOS): a control's hover highlight stayed lit after the pointer left the editor.
- Same sound, controls and parameters as 1.2.0; sessions saved with 1.0 to 1.2.0 open unchanged.
- Built on OpenPluginSDK 247999b.

## Requirements and formats

| Platform | Download | Formats |
|---|---|---|
| macOS 11 or later, Apple silicon and Intel (universal) | `DualSone-1.2.1-macos.pkg` | VST3, AU, CLAP, LV2, AAX |
| Windows 10 or later, 64-bit | `DualSone-1.2.1-windows-x64-setup.exe` | VST3, CLAP, LV2 |
| Linux x86_64, glibc 2.34 or later (Ubuntu 22.04 and later) | `DualSone-1.2.1-linux-x86_64.tar.gz` | VST3, CLAP, LV2 |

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
- **Hosts, on a test build of 1.2.0's code before its last SDK updates (not re-run for 1.2.1):** a scripted host
  suite in REAPER (VST3 and CLAP: loads, finite and repeatable output, every parameter changes the sound and has a
  control, state survives save and reopen, editor reopens); a headless host suite in OpenGrid9 (VST3, AU, LV2);
  Pro Tools 2025.10 (scan and PACE check, insert, editor, levels, bypass, save and reopen). That build did not
  apply editor changes made in Pro Tools during playback; 1.2.0's SDK update fixes this and an SDK test proves the
  fix.
- **Windows and Linux** (built on GitHub Actions): the same unit and conformance tests (all but the editor's
  paint-time test, whose budget is set on the Mac), pluginval at strictness 10 (VST3), clap-validator (CLAP) and,
  on Linux, lv2_validate (LV2).

## Known limits

- No Standalone app, and no AAX for Windows.
- Live control in Pro Tools (a knob moved during playback) has not been re-tested on 1.2.0 or 1.2.1.
- The hover fix comes from OpenPluginSDK; it has not been tried by hand in a host on DualSone.
- The Windows and Linux builds pass their tests and validators but have not been tried in a host, and the editor's
  drawing speed has not been measured on those systems. The Windows installer is not code-signed.
- No listening test was made on this build; its sound was checked by measurement against the previous engine.
- Automation drawn exactly half-way between two choices (Detector, Mode, Slow Window) picks the upper choice;
  1.1.1 picked the even one. Hosts send exact choice values, so normal use is not affected.
- In OpenGrid9, LV2 renders of the same audio differ slightly from one render to the next (-42.7 dB), as with
  1.1.1.

## Files

- `DualSone-1.2.1-macos.pkg` and `.sha256`: macOS installer
- `DualSone-1.2.1-windows-x64-setup.exe` and `.sha256`: Windows installer
- `DualSone-1.2.1-linux-x86_64.tar.gz` and `.sha256`: Linux archive
- `DualSone-User-Manual.pdf`: user manual
- `opengrid-manifest.json`: download index for the OpenGrid Plugin Manager
