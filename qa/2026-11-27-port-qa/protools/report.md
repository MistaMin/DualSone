# DualSone port in Pro Tools (AAX), 2026-11-27

Pro Tools Studio 2025.10, macOS 15.7.5, Playback Engine "Pro Tools Aggregate I/O" (the device used before), 48 kHz.
Build: `dist/rust/DualSone.aaxplugin` (01:06, SDK 19fac89), copied to `dist/pace/` and signed with Developer ID
(ZQYU67JUBH) and PACE (wrap configuration "DualSone" 6E848CB0-D570-11F1-804C-005056928F3B; product GUID
4E938460-D570-11F1-804C-005056928F3B, the same as 1.1.1). Installed binary: `installed.sha256` (same as `dist/pace`).
Session: `sessions/DualSone-PT/DualSone-PT.ptx`, made with PTSL (CreateSession, CreateNewTracks). Stereo audio track
"DS": insert A Signal Generator (mono, multi-mono on the stereo track, -20 dBFS), insert B DualSone (stereo).
Pro Tools ran visibly (owner's OK); real clicks with cliclick, PTSL for the session.

| Check | Result | Evidence |
|---|---|---|
| Scan and PACE check | PASS: "Scanning Plugins: DualSone", "Checking Plugin Auths: DualSone.aaxplugin" | `evidence/protools-log-dualsone.txt` |
| Insert list | PASS: "DualSone (stereo)" and "DualSone (mono)" | `evidence/06-search-dualsone.png` |
| Insert, no engine errors | PASS: InstantiatePlugIn "DualSone"; no "stuck plugin", -9004 or -9173 | log |
| Editor opens, every section drawn, meters live | PASS (Modern look, system fonts) | `evidence/07-dualsone-window.png` |
| Level at defaults | PASS: track peak -20.2 = DualSone's output meter (slow GR -0.2 at -20 LUFS, threshold -18) | `evidence/09-peak-dualsone-on-2x.png` |
| Bypass (plugin header) | PASS: -20.0, the input level | `evidence/10-*` |
| A control changes the sound live | **FAIL**: Output dragged in the editor to +8, then 0, then +5, then 0 dB: the editor showed each value, the audio played +1 dB every time (track peak and DualSone's output meter -19.2). Closing and reopening the editor showed the dragged value. A bypass off/on cycle did not correct it | `evidence/11-*`, `13-*`, `14-*`, `15-*`, `17a-*`, `17b-*` |
| Save, close, reopen (PTSL) | PASS: Output +5 dB restored in the editor and in the audio (-15.2 = -20.2 + 5) | `evidence/16-*` |
| Latency shown | 45.0 ms in the editor; Pro Tools' delay compensation view not read | |

## The live-control failure (open)

Confirmed two ways: Pro Tools' track peak and the plugin's own output meter agree, and the reopened session plays
the saved value. So the value reaches the parameter store and the session, but not the audio, while the session is
live. The audio's value is not the last one dragged and not the first step of a drag (0 to +8 and 8 to 0 both gave
+1). The AAX shell (`native/aax`, unchanged from 19fac89 to 1f608fe) posts the whole controls packet from
GenerateCoefficients in table order and the algorithm applies changed slots; reading it did not show the fault.
Hypothesis that fits all four readings (not confirmed): the audio receives the normalized value as the plain one.
Output is a stepped parameter (49 whole-dB steps), which the shell describes to AAX as discrete; its normalized
values for +8, +5 and 0 dB are 0.67, 0.60 and 0.50, and each snaps to the +1 dB step (the port rounds half up).
The SDK's Example Gain, whose live drags worked on 2026-11-15, has a continuous gain. Not yet known: whether host
automation changes reach the audio live, and whether another OpenPluginSDK AAX
(the SDK's Example Gain worked on 2026-11-15) shows it. Next step: reproduce without Pro Tools in the SDK's AAX
fake host (editor gesture, then GenerateCoefficients, then a process call), then fix where it fails.

### Cause (found in the code, 2026-11-27)

DualSone declares its float parameters normalized in the format shells (`src/params.rs`:
`FLOATS = HostSpace::CLAP.union(HostSpace::SHELLS)`, as the JUCE build showed hosts 0..1). The AAX shell's
parameters therefore hold 0..1 values, and the controls packet carries them; `OpenPluginAAXProcess.cpp` sends each
changed slot as `OP_EVENT_PARAM_PLAIN`. In the SDK, `crates/openplugin-host/src/block.rs` stores a
`EVENT_PARAM_PLAIN` event unconverted (`self.plane.store(index, value)`), while `set_plain` (`shell.rs`, used by state
loads) converts from the shell's space (`store_host`). So a live edit stores 0.50 to 0.67 as dB, which Output's
whole-dB steps snap to +1 dB. The first packet after insert or reopen matches what the engine reports through
`get_plain` (also in shell space), so no event is sent and the loaded value stands.
Why other plugins and formats pass: OpenDynamics does not use `HostSpace::SHELLS` (its Output, also 49 steps, works
live in Pro Tools, checked by its session on 2026-11-27); VST3 sends `OP_EVENT_PARAM_NORMALIZED`, which is converted.
The AU shell also sends `OP_EVENT_PARAM_PLAIN` (`native/au/OpenPluginAU.cpp:172`): check whether it converts before
trusting AU automation ramps for DualSone.
Other OpenGrid plug-ins that declare parameters in `HostSpace::SHELLS` (grep, 2026-11-27) are probably affected the
same way in AAX, not tested: HarmonicCompressor, HybridEQ, OpenPreamp, OpenPreamp-adaa, TubeChannel (`params.rs` in each).
Fix belongs in the SDK (convert shell-space plain events, as `set_plain` does, or have the AAX shell send them
through the same conversion); DualSone dropping `SHELLS` would change what AU and AAX hosts see from 1.1.1.

### Fixed (2026-11-27)

OpenPluginSDK pull request #63 (merge 07f97e1): both places `block.rs` applies a plain event now store it with
`store_host`, as `set_plain` does. Its test `a_plain_event_carries_the_host_value_as_set_plain_does`
(`crates/openplugin-host/tests/shell_host_space.rs`) failed before the fix ("the plugin got 20 Hz, not 376.0603 Hz")
and passes after; the SDK's 20 CI checks pass. DualSone 1.2.0 is pinned to 07f97e1. Not re-tested in Pro Tools:
the owner chose to release without the re-test (a Pro Tools not started by this session was open).

## Other notes

- The port's AAX bundle id is `com.opengrid.dualsone.aax`; 1.1.1's is `com.opengrid.dualsone`. Pro Tools matched
  the plugin by its AAX ids; the bundle id only names the cache file.
- Pro Tools asked about sending usage data to Avid; answered No (the owner's choice was unknown; Preferences >
  Operation > Diagnostics changes it).
- Installation incident: the 1.1.1 AAX was still installed when the test build was copied to the same path, and the
  copy overwrote it in place (an ACL on the Avid folder gives the user write access). The 1.1.1 AAX was taken again
  from the release installer (GitHub v1.1.1 `DualSone-1.1.1-macos.pkg`, sha256 as published, notarized, signed
  2026-11-14; the AAX inside verified with codesign and wraptool) and kept in
  `~/Library/Audio/DualSone-1.1.1-moved-aside-2026-11-26/`; `RESTORE.sh` installs it back as root.
