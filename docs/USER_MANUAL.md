# DualSone User Manual

DualSone is a dual-engine loudness compressor by OpenGrid. One engine levels the loudness you hear over time, the other controls transients that jump out of it. The audio path is only a delay and a gain, so DualSone adds no phase shift and no colour: below the threshold the output is an exact, delayed copy of the input.

![DualSone, Cyber look](images/dualsone-cyber.png)

<!-- TOC -->

## Quick start

1. Insert DualSone on a track, a bus or the master. It works in mono and stereo.
2. If the source is very quiet or very hot, set **Input** first so the INPUT meter sits in a sensible range.
3. Set **Threshold** to about the loudness you want to keep (the LOUDNESS readout in the header shows the loudness of the last 2 seconds; CREST shows how far the hits of the last 2 seconds stood out). Everything louder than the threshold is brought down.
4. Leave **Mode** on **Parallel** to begin with: the slow engine levels the loudness and the fast engine tames peaks.
5. Watch the **GAIN REDUCTION** meter: the cyan row is the slow engine, the magenta row is the fast engine. A few dB on each is a gentle, natural setting.
6. Switch on **Autogain** to compare with bypass at the same loudness, or use **Output** to match the level by hand. Switch on **Delta** to hear only what the compression takes away.

> **Tip.** DualSone has a constant latency of 45 ms, reported to the host. Hosts with delay compensation keep everything in time, and bypass keeps the same delay, so switching it never moves the track.

## Installing

DualSone comes as VST3, Audio Unit, CLAP, LV2 and AAX plug-ins for macOS (Apple silicon and Intel, macOS 11 or later), and as VST3, CLAP and LV2 plug-ins for Windows (10 or later, 64-bit) and Linux (x86_64). The OpenGrid Plugin Manager or the macOS and Windows installers put it into the standard plug-in folders; on Linux, copy the folders from the archive to `~/.vst3`, `~/.clap` and `~/.lv2`. In your host it appears as **DualSone** by **OpenGrid**, in the dynamics or compressor group.

## How it works

Hearing judges loudness over a few hundred milliseconds, but notices sharp transients within a few milliseconds. DualSone has one engine for each:

- **Slow engine (loudness).** A leveller driven by broadcast-standard loudness (ITU-R BS.1770, K-weighted). It measures over 200 ms, 400 ms or 3 s and brings the loudness down toward the threshold with its own ratio, attack and release. It holds its gain in pauses instead of releasing, so breaks and quiet passages do not pump up.
- **Fast engine (crest).** Watches 5 ms loudness and reacts only to what stands more than **Crest** dB above the programme's loudness. It looks ahead, so the gain is already down when a transient plays and comes back symmetrically around it: no clicks, and the hit's leading edge is not let through.

Both engines only compute a gain. The audio itself is just delayed and multiplied by that gain, which is why DualSone is phase-clean.

## The interface

The window has three rows: the header, the meters, and the controls in three sections (Main, Slow and Fast).

### Header

- **Look switch** (CYBER, MODERN, DARK, MATRIX): the four looks share one layout. The choice is saved with the session, and new instances open in the look you chose last.
- **WATERFALL** shows the waterfall over the meters and controls (below).
- **LOUDNESS**: the current loudness as the slow engine measures it, in LUFS, or in dB with the RMS detector (the same measurement without K-weighting).
- **CREST**: how far the current short-term peaks stand above the loudness, in dB. It shows dashes until there is audio to measure, and after 2 s of silence.
- **LATENCY**: the plugin's delay, 45 ms.

### Meters

- **INPUT** and **OUTPUT**: left (outer row) and right (inner row) with VU-style ballistics, a peak lamp that holds for 3 seconds, and PEAK readouts.
- **GAIN REDUCTION**: the slow engine (cyan) and the fast engine (magenta), lighting from the right as reduction grows, with SLOW GR and FAST GR readouts.

### Looks

| Look | Character |
|---|---|
| Cyber | Neon knobs, glowing strokes and scanlines on a dark grid. Cyan is the slow engine, magenta the fast engine, yellow the main controls |
| Modern | Light, flat cards with thin lines. Blue is the slow engine, coral the fast engine |
| Dark | The Modern layout in dark grey |
| Matrix | Green terminal style on black with digital rain. Green is the slow engine, lime the fast engine |

![Modern look](images/dualsone-modern.png)

![Dark look](images/dualsone-dark.png)

![Matrix look](images/dualsone-matrix.png)

## Controls

### Main

- **Input**: gain before everything else (-24 to +24 dB). The INPUT meter, both detectors and the compressed signal all see the signal after it; host bypass does not.
- **Mode** chooses how the two engines work together (see Modes).
- **Detector**: **LUFS** (K-weighted, how loud it sounds, the default) or **RMS** (flat, every frequency counts the same).
- **Threshold** (LUFS): the slow engine's threshold, and the floor for the fast engine: transients that stay below it are left alone.
- **Mix**: blends the compressed and the dry signal. The dry signal is delayed by the same 45 ms, so parallel compression is phase-coherent and never combs.
- **Output**: output gain after compression (and after Autogain, so it stays a trim).
- **Autogain**: makes the output as loud as the input (before Input), measured in loudness units (LU) the way BS.1770 measures loudness, so you compare the compression at equal loudness. The make-up it applies shows under its caption. It learns within a second of playback, holds through pauses, follows a knob move within a few seconds, and averages over up to 10 s, so it makes up the average reduction without undoing the leveller's work between quiet and loud sections. Right after you move **Input** it follows closely for a few seconds (three times the longer of Slow Attack and Release), so the level stays matched while you set the drive; during those seconds it also evens out the leveller's work between sections. With Autogain on, **Input** sets how hard you drive the compressor without changing the output loudness.
- **Delta**: plays only what the compression removes (the dry signal minus the compressed one), before Output and Autogain. With Autogain on it also gives back the Input gain, so it stays at the level of the source however hard you drive Input. Below the threshold it is silent. Use it to hear which transients the fast engine takes and how much level the leveller takes; switch it off before you render.

Threshold, Input, Output, Crest and both Ratios move in whole steps (1 dB, 1:1). Times show at most three digits: they switch to seconds from 1000 ms and to microseconds below 1 ms. You can type values with units, for example `2.5 s` or `500 us`.

### Slow engine

- **On**: switches the slow engine on or off.
- **Ratio**: how strongly loudness above the threshold is reduced.
- **Attack** and **Release**: how fast the leveller follows a rise and a fall in loudness (50 ms to 5 s, 100 ms to 10 s).
- **Window**: how long the loudness is measured over. **400 ms** (the default) is the broadcast "momentary" loudness, **3 s** the "short-term" loudness for slow, smooth levelling, and **200 ms** reacts sooner, which helps most with a short attack.

### Fast engine

- **On**: switches the fast engine on or off.
- **Crest** (dB): how far a transient may rise above the loudness before it is reduced. Lower values catch more.
- **Ratio**: how strongly transients above the crest are reduced.
- **Attack** (0.5 to 30 ms): the length of the gain ramp around a transient. Short is tight, long is soft.
- **Release** (5 ms to 1 s): how fast the gain recovers after a transient.
- **Lookahead** (%): at 100 % the gain is fully down when the transient plays. At 0 % the ramp starts as the transient plays, so the attack passes through, as with a classic compressor. Values in between move the ramp without changing its shape.

## Modes

| Mode | How the engines relate | Good for |
|---|---|---|
| Parallel | Independent: the slow engine handles loudness, the fast engine handles peaks | General use, mix bus, transparent control |
| Series | The fast engine works first; the slow engine hears the result | Tighter overall control, vocals, dialogue |
| Fast-led | The fast engine compresses everything above Threshold + Crest and does most of the work; the slow engine levels what is left | Punchier, more obvious compression; drums |
| Mix | Halfway between Parallel and Fast-led | A middle ground |

Switching modes crossfades over 50 ms between finished gain curves, so you can switch or automate the mode while playing without clicks or jumps.

## Waterfall

**WATERFALL** shows, over the meters and controls, what DualSone is doing to the sound over the last few seconds. Press it again to go back to the controls.

![3D waterfall](images/waterfall-3d.png)

- **3D** (the default): spectrum slices from 20 Hz to 20 kHz recede into the distance, newest at the front. Each slice is the output spectrum, with the input spectrum as a faint line above it: the gap is what the compressor took, frequency by frequency. The colour of each slice's edge shows that moment's total gain reduction. The wall on the right shows the slow engine's reduction and the total (slow plus fast).
- **2D**: levels and gain reduction over the last 10 seconds on one dB scale.

![2D waterfall](images/waterfall-2d.png)

The input is delayed by the plugin's latency before it is shown, so input and output in the view are always the same moment of audio.

## Tips

- **Mastering and mix bus:** Parallel, LUFS, slow window 3 s, slow ratio 2:1 (ratios move in whole steps), crest 6 to 9 dB. Gentle and transparent.
- **Vocals and dialogue:** Series, 400 ms window, slow attack 300 to 800 ms, crest 4 to 6 dB.
- **Drums:** Fast-led, fast attack 2 to 5 ms, lookahead 50 to 100 %, then use **Mix** for parallel compression.
- **Keep the punch:** lower **Lookahead** toward 0 % to let the start of each hit through.
- Automation of every control is smooth, including Mode, Attack and Lookahead.

## Specifications

| Item | Value |
|---|---|
| Latency | 45 ms, constant at every sample rate (2160 samples at 48 kHz), reported to the host |
| Audio path | Delay times gain: no added phase shift; exact (bit-identical) below threshold |
| Distortion | Steady tones 20 Hz to 15 kHz under compression: THD+N at the numerical floor (below -140 dB) |
| Sample rates | 44.1 to 192 kHz |
| CPU | About 1 % of one core at 48 kHz (Apple silicon) |
| Channels | Mono and stereo, linked detection |
| Formats | macOS 11 or later (Apple silicon and Intel): VST3, Audio Unit, CLAP, LV2, AAX. Windows 10 or later (64-bit) and Linux (x86_64): VST3, CLAP, LV2 |

<!-- PARAMETERS -->

## Support

DualSone is made by OpenGrid. Updates are delivered through the OpenGrid Plugin Manager.

AAX and Pro Tools are trademarks of Avid Technology, Inc. VST is a trademark of Steinberg Media Technologies GmbH. Audio Units is a trademark of Apple Inc.
