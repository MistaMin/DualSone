# ADR-004: Autogain measured in LU, gain averaged in dB, memory half the time heard (up to 10 s)

Status: accepted
Date and owner: 2026-11-14, engineering
Source / dependency / binary identity (ledger ids): Autogain and Delta feature (1.2 scope)

## Problem and constraints
Autogain should make the output as loud as the input to the ear, so a comparison with bypass judges the
compression and not the level. It must not pump, must not swell in pauses, must not undo the slow engine's
levelling between sections, and the audio path must stay delay times gain (bit-exact when nothing is compressed).

## Options considered
1. Flat RMS ratio of output to input: rejected. Bass energy decides the make-up; the ear weights it less.
2. K-weighted (BS.1770) energy ratio, power-averaged (true integrated-loudness match): rejected after measurement.
   A moment of little compression (the leveller's own attack at playback start) dominates a power average,
   since one uncompressed second outweighs 25 s at 14 dB down. The make-up crept by 2.5 dB over 20 s and missed
   by up to 3.6 LU.
3. Static make-up from the gain curves: rejected. It cannot know the programme's crest or the mode's interplay.
4. K-weighted, gated, energy-weighted mean of the compression gain in dB (chosen).

## Experiment and evidence
Offline simulation over the core's own gain traces (noise with 8 s loud and quiet sections, Parallel and
Fast-led) compared cumulative 30 s, memory t/2 or t/4 capped at 10 s or 30 s, and a 3 s exponential, in power
and in dB. Chosen design, in the core tests (CoreTests "autogain ..."): steady noise within 0.02 LU (BS.1770
integrated) in every mode; 4 s sections: contrast changed by at most 0.54 dB and integrated within 0.18 LU;
+12 dB Input within 0.18 LU of the signal before Input; holds through a 5 s pause (0.01 dB); after a threshold
move within 1 dB of the reduction 6 s later (the leveller's own 2.5 s release dominates); bit-exact when
nothing is compressed.

## Acceptance criteria and result
Within 0.5 LU on steady material, every mode: met (0.02 LU).

## Decision and scope
Averaging weight 4 / samples heard (weights rise as t^3, mean age t / 5) up to a 10 s memory; 0.5 s memory
after any change to a setting that shapes the compression; nothing applied before 0.4 s of active audio;
+/-24 dB clamp; 20 ms glide. The make-up also undoes Input, so Input becomes drive at constant loudness.
Output stays a trim after Autogain. Delta (dry minus compressed) is taken before Output and Autogain's
make-up; with Autogain on it gives back the Input gain, so driving Input does not make Delta louder than
the autogained output (found in listening, 2026-11-14: Input +10 dB made Delta jump ~10 dB on switching).

## Consequences and known limits
Averaging in dB rather than power leaves a small bias when the gain swings widely inside a section (Jensen);
measured below 0.5 LU here. Long sections (> 10 s) of a very different level are gradually made up, which
partly offsets levelling across them.

## Revisit conditions
Listening reports of drift on real programme, or a request for a selectable autogain speed.
