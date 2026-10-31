# Distortion, precision and aliasing investigation (2026-10-31)

Questions: can THD be reduced further; is there a benefit to 64/96/144-bit internal processing.
All measurements are from scratch programs against the core; the two fixes below have permanent tests.

## 1. Steady tones: already at the float floor

THD+N of a compressed steady tone (fast-led, threshold −30, about 13–18 dB GR):

| Tone | float32 core | 64-bit gain path | ideal, rounded to float32 | ideal, rounded to 24-bit |
|---|---|---|---|---|
| 50 Hz | −150.9 dB | −150.6 dB | −153.8 dB | −127.6 dB |
| 1 kHz | −151.3 dB | −151.4 dB | −152.1 dB | −125.0 dB |
| 10 kHz | −154.6 dB | −161.2 dB | −154.6 dB | −123.7 dB |

Wider audio math gains nothing usable: the output is 32-bit float in every host, and a 24-bit file holds ~25 dB less.

## 2. Dynamic splatter: a corner when a hit lands on an unfinished release (fixed)

1 kHz tone with 30 ms Hann bursts every 250 ms, fast-led, 6:1. With a 100 ms release the next hit's lookahead
dip met the still-releasing gain at a corner; 99 % of the gain's energy above 200 Hz sat there. A third smoothing
box (tested first) changed nothing (±0.7 dB). The fix bends the releasing gain down as the dip closes in
(within 6 dB) so they meet with the same slope:

| Attack | Release | Gain >200 Hz before → after | Output 0.2–1 kHz off the tone before → after |
|---|---|---|---|
| 0.5 ms | 100 ms | −49.9 → −65.3 dB | −49.3 → −62.9 dB |
| 2 ms | 100 ms | −52.0 → −69.4 dB | −51.5 → −63.8 dB |
| 2 ms | 300 ms | −53.6 → −67.9 dB | −54.3 → −60.2 dB |
| 10 ms | 300 ms | −83.4 → −98.5 dB | −61.5 → −61.5 dB (envelope-dominated) |
| any | 20 ms | unchanged (no corner) | unchanged |

Test: `a hit during a release joins it smoothly` (old core −50.8 dB vs −66.3 dB: FAIL; new −67.9 dB: PASS).

## 3. Precision: float recursive state stalled the leveller (fixed)

Leveller error after settling, steady noise, 4:1, 3 s window:

| Rate | Attack / release | float state (attack / release) | double state |
|---|---|---|---|
| 48 kHz | 1 s / 2 s | +0.035 / −0.084 dB | −0.002 / −0.013 dB |
| 48 kHz | 5 s / 10 s | +0.203 / −0.439 dB | −0.007 / −0.007 dB |
| 192 kHz | 1 s / 2 s | +0.179 / −0.361 dB | 0.000 / −0.011 dB |
| 192 kHz | 5 s / 10 s | +0.907 / −0.568 dB | +0.003 / +0.003 dB |

Test: `192 kHz, 2 s attack / 4 s release: the leveller reaches its target` (old core 0.710 dB: FAIL; new 0.002 dB: PASS).

## 4. Aliasing at 44.1 kHz: negligible, no oversampling

Fold-back level relative to a high tone = gain spectrum energy beyond (22.05 kHz − tone). Kick pattern, 8:1:

| Setting | 18 kHz | 20 kHz | 21 kHz | 21.5 kHz |
|---|---|---|---|---|
| fast-led 0.5 ms / 5 ms (24 dB GR) | −96 | −68 | −50 | −41 dB |
| fast-led 2 ms / 50 ms | −123 | −101 | −81 | −53 dB |
| fast-led 10 ms / 100 ms | −146 | −136 | −111 | −93 dB |
| parallel, defaults | −156 | −154 | −142 | −120 dB |

Folds land at roughly 19.5–22 kHz. Oversampling the multiply would cost filters, latency and pre-ringing.

## Behaviour changes

- Parallel is no longer bit-identical to c98f621 (double state rounds differently; the join adds up to ~0.2 dB
  reduction at the moment a hit meets a release).
