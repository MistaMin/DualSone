# Plugin QA: VST3: Dual Loudness Comp (MinComp)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | VST3: Dual Loudness Comp (MinComp), 20 parameters |
| finite output | PASS | peak -4.7 dBFS |
| not silent | PASS | rms -17.2 dBFS |
| deterministic render | PASS | repeat differs by -240.0 dB |
| editor opens | PASS | 740x597, 0.0% animates by itself |
| every parameter changes the sound | FAIL | the conditional retry could not run: every random-state render was silent (audio went silent mid-run; re-run before judging: Fast On) |
| every parameter is shown in the GUI | FAIL | Fast Lookahead, Bypass, Wet |
| state survives save and reopen | PASS |  |
| editor reopens | PASS | 5 close/open cycles |

| # | Parameter | Context | Audio | Visual |
|---|---|---|---|---|
| 0 | Detector |  | ok (-21.2 dB) | ok (0.102%) |
| 1 | Mode |  | ok (-26.9 dB) | ok (0.070%) |
| 2 | Threshold |  | ok (-8.0 dB) | ok (0.224%) |
| 3 | Mix |  | ok (-11.5 dB) | ok (0.378%) |
| 4 | Output |  | ok (-0.6 dB) | ok (0.272%) |
| 5 | Slow On |  | ok (-11.5 dB) | ok (0.005%) |
| 6 | Slow Ratio |  | ok (-11.5 dB) | ok (0.239%) |
| 7 | Slow Attack |  | ok (-19.6 dB) | ok (0.293%) |
| 8 | Slow Release |  | ok (-43.9 dB) | ok (0.298%) |
| 9 | Slow Window |  | ok (-26.7 dB) | ok (0.063%) |
| 10 | Fast On |  | skipped (no audible random state) (-240.0 dB) | ok (0.005%) |
| 11 | Fast Crest |  | ok (-4.7 dB) | ok (0.287%) |
| 12 | Fast Ratio |  | ok (-4.7 dB) | ok (0.239%) |
| 13 | Fast Attack |  | ok (-4.7 dB) | ok (0.172%) |
| 14 | Fast Release |  | ok (-4.7 dB) | ok (0.270%) |
| 15 | Fast Lookahead |  | ok (-4.7 dB) | NOT SHOWN (0.000%) |
| 16 | Bypass |  | ok (-4.7 dB) | NOT SHOWN (0.000%) |
| 17 | Bypass |  | ok (-4.7 dB) | ok (0.517%) |
| 18 | Wet |  | ok (-4.7 dB) | NOT SHOWN (0.000%) |
| 19 | Delta |  | ok (-4.7 dB) | ok (0.055%) |
