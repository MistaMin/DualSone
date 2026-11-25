# Gain ledger: DualSone

Convention: dBFS is **peak** for levels and peak meters; loudness is LUFS (BS.1770, K-weighted) or dB RMS
(flat detector). There is no analogue alignment or interface pad: the plugin is digital (ADR-001), and the
audio path is `out = (x * input)[n - latency] * (mix * g + (1 - mix)) * output`.

```text
internal  = host * input[n],  input = 10^(inputDb / 20) gliding ~20 ms (exactly 1 at 0 dB)
detector  = K-weighted (or flat) internal, channel power sum (BS.1770 link)
host out  = host[n - latency] * input[n - latency] * (mix * gain + 1 - mix) * 10^(outputDb / 20) * autogain
            (Autogain on: the input factor is left out; host bypass crossfades the whole factor to exactly 1)
```

Applied once each, all inside `DualLoudnessCore::process` (since 2026-11-25): Input on the detector signal at once
and, through a latency-long delay of the gain value, on the audio when it plays; Output, Autogain, Delta and the
bypass crossfade in the same output gain. The processor's INPUT meter and waterfall input are host x input[n]
(`Trace::inputGain`).

| Point | Units | Stimulus | Expected | Measured | Overload policy | Evidence |
|---|---|---|---|---|---|---|
| Host input | float | 100 Hz sine, 0.05 peak | unchanged at Input 0 dB | bit-exact (below threshold, every mode) | float, no clamp | core tests, C3 |
| Input gain | dB | same, Input +6 dB | x2.000 once settled; no click while gliding | 0.00000 dB error; largest step 0.00131 (limit 0.0014) | float, no clamp | plugin test "Input gain" |
| Detector input | LUFS | EBU Tech 3341 signals | -23.0 LUFS reads -23.0 | within 0.1 LU | n/a | core test (EBU 3341) |
| Host output | float | default settings, below threshold | delayed copy of the input | bit-exact, delay 2160 samples at 48 kHz | float, no clamp; peak lamp reads over 0 dBFS | core tests, C3 |
| Host bypass | float | Input +6 dB, bypassed | delayed, untouched input | difference 0 | n/a | plugin test "Input gain" |

## Meters

| Tap | Quantity | Ballistics | Test signals (DC, sine, burst, silence, clip; editor closed) |
|---|---|---|---|
| INPUT meter, after Input gain | VU reading of each channel | ArcVu reference: 2nd order, 14 rad/s, damping 0.82 (IEC 60268-17 / ANSI C16.5): 99 % in 300 ms, about 1 % overshoot, same fall | sine 100 Hz / 1 kHz / 10 kHz at 44.1 / 48 / 96 kHz: RMS within 0.05 dB; step: rise 294.9 ms, overshoot 1.11 %, fall 294.9 ms; 96 kHz / 37-sample blocks identical within 0.1 ms |
| INPUT / OUTPUT peak lamp | sample peak | holds 3 s, then 1.6 s time constant (ArcVu) | held +6.02 dB for 3 s, -2.67 dB 1.6 s later (expected -2.67) |
| INPUT / OUTPUT PEAK number | highest sample peak | holds 5 s, then live | 6.02 dB at 4.95 s, live at 5.05 s |
| OUTPUT meter, after Output gain | as INPUT | as INPUT | as INPUT (same code) |
| LOUDNESS readout | slow detector loudness | BS.1770 momentary (400 ms) or the chosen window; live | EBU 3341 calibration (core test) |
| SLOW GR / FAST GR | engine gain reduction | live, per block | meters report GR (plugin test) |
| Silence / over-full-scale | | floor, never NaN; no wrap | silent channel -180 dB; +6 dBFS reads +6.02 |

Numeric readout behaviour (the user's choice, 2026-11-01): keep as is. PEAK holds 5 s like ArcVu;
LOUDNESS, CREST and GR stay live, as BS.1770 momentary meters read.
