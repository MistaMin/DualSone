# Changelog

## Unreleased

- Built on OpenPluginSDK 1461b36; sound, parameters and sessions are unchanged.
- Fixed (VST3): an offline render starts on the session's settings, where the first moments could run on the defaults,
  and no raw input gets into a render.
- Fixed (VST3 on Linux): a typed value shows in the editor at once while the host is stopped.

## 1.2.1 (2026-11-29)

- Fixed (macOS): a control's hover highlight stayed lit after the pointer left the editor. Built on OpenPluginSDK
  247999b; sound, parameters and sessions are unchanged.

## 1.2.0 (2026-11-27)

- New engine: DualSone is rebuilt on OpenPluginSDK (Rust) with the same sound, controls and looks. To hosts it is
  the same plugin as 1.0 to 1.1.1: every format and parameter id is kept and sessions open both ways. The audio
  matches the previous engine with the fixes below (within 0.01 dB per 250 ms in each tested setting).
- New: Windows (VST3, CLAP, LV2; 64-bit, Windows 10 or later) and Linux (VST3, CLAP, LV2; x86_64) downloads.
- The editor draws with the computer's own fonts, as before; a computer with none of them (Linux) gets Source
  Sans Pro, which comes with the plugin.
- The 3D and 2D keys are 24 points tall (22 before), so their labels are at least 8 pt; the Cyber keys keep their
  labels clear of the neon tube.
- Fixed: switching Slow Window to a longer setting during playback made the loudness read up to 8.7 LU too
  high, and the leveller over-compress, for a few seconds.
- Fixed: leaving host bypass with Input gain set started from the wrong level (2.6 dB too loud for about a
  second at Input +12 dB). The detectors now hear the Input gain through bypass; bypass is still the exact
  delayed input.
- Fixed: after a reset the next render was not always bit-identical (differences around -80 dB).
- Fixed: the 2D waterfall showed old audio for a while after the editor was reopened.
- The editor follows the look of a session or preset loaded while it is open.
- Mode, Detector, Window, the look switch and the WATERFALL button work from the keyboard (Tab, arrow keys,
  Return) and are announced to screen readers.
- Fixed: entering or leaving host bypass, and moving Input with Autogain on, made a gain jump for 45 ms (up to
  +23 dB with Input +24 / Output -24). Input now reaches the audio together with the gain it was heard with, and
  bypass is one crossfade of the whole gain; the bypassed output is still the exact delayed input.
- Fixed: after lowering Input with Autogain on, the leveller held for seconds (an Input move was taken for a quiet
  passage) and the output then came out up to 4 LU too loud. Autogain weighs what it heard by the loudness before
  Input, and right after an Input move it follows the leveller closely while it settles, so the level stays matched
  (within 0.3 LU from 3 s after the move) while you set the drive.
- Fixed: switching Slow Window cost up to 2 ms in one audio block at 192 kHz (missed deadlines at small buffers);
  it is now immediate and free. Each instance uses 1.15 MB less memory at 48 kHz (4.6 MB at 192 kHz).
- Fixed: CREST read about 190 dB for a moment when audio started after silence, and 0.0 dB in silence (it now
  shows dashes). LOUDNESS shows dB, not LUFS, with the RMS detector. LATENCY is right when the editor opens before
  playback.
- Fixed: a host saving or loading the session on another thread while the editor was open could crash (data race
  on the look). A session now keeps its look even when it was saved without touching the look switch.
- Fixed: an empty audio block reset the gain-reduction meters; reset() now also clears the 2 s readouts; the first
  3D waterfall slice after reopening showed old gain reduction; the 2D threshold line did not move while paused.
- The 3D waterfall paints within a 45 ms frame at 2x, the 2D waterfall and the closed editor within a 30 Hz frame
  (measured in process).

## 1.1.1 (2026-11-14)

- New **Autogain**: matches the output's loudness to the input's (before Input gain), measured in LU on
  K-weighted, gated audio; the make-up shows under the switch. Steady compressed material comes out within
  0.5 LU of the input in every mode (measured 0.02 LU), and the leveller's contrast between sections is kept.
- New **Delta**: plays only what the compression removes (dry minus compressed, before Output and Autogain).
  Compressed + Delta nulls against the delayed input. With Autogain on, Delta also gives back the Input
  gain, so driving Input does not make it louder.
- Both are crossfades of the gain, so the audio path stays delay times gain; host bypass glides them out.
  Sessions from 1.1.0 load with both off.
- The LOUDNESS and CREST readouts are measured over the last 2 s instead of following every 400 ms window:
  loudness is the energy mean (silence skipped), crest the highest value.
- The AUTOGAIN and DELTA captions sit beside their own switches, with a divider between the pairs.

## 1.1.0 (2026-11-01)

- New **Input** gain (-24 to +24 dB) at the start of the signal path, before the meters and detectors.
- Threshold, Input, Output, Crest and the ratios move in whole steps; values show at most three digits
  (seconds from 1000 ms, microseconds below 1 ms) and accept typed units. Sessions from 1.0.0 load with
  each of these values rounded to the nearest whole step and Input at 0 dB.
- Meter ballistics measured against the ArcVu reference (VU rise and fall 295 ms, overshoot 1.1 %).

## 1.0.0 (2026-10-31)

First release.

- Two-engine loudness compressor: a BS.1770 loudness leveller (200 ms, 400 ms or 3 s window) and a
  symmetric lookahead crest engine for transients.
- Phase-clean audio path (delay times gain): bit-exact below threshold, steady-tone distortion at the
  numerical floor, constant 45 ms latency kept through host bypass.
- Four modes (Parallel, Series, Fast-led, Mix) that crossfade without clicks; phase-coherent Mix.
- Four looks (Cyber, Modern, Dark, Matrix) with ArcVu-style lamp meters.
- Waterfall window: 3D spectral waterfall of input against output with slow and total gain reduction,
  and a 2D level history.
- macOS universal (Apple silicon and Intel, macOS 11 or later): VST3, Audio Unit, CLAP, LV2 and AAX.
