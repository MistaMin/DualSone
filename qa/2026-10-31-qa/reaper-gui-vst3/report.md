# Plugin QA: VST3: Dual Loudness Comp (MinComp)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | VST3: Dual Loudness Comp (MinComp), 20 parameters |
| finite output | PASS | peak -4.7 dBFS |
| not silent | PASS | rms -17.2 dBFS |
| deterministic render | PASS | repeat differs by -240.0 dB |
| editor opens | PASS | 1000x689, 0.0% animates by itself |
| every parameter changes the sound | PASS |  |
| every parameter is shown in the GUI | PASS |  |
| state survives save and reopen | PASS |  |
| editor reopens | PASS | 5 close/open cycles |

| # | Parameter | Context | Audio | Visual |
|---|---|---|---|---|
| 0 | Detector |  | ok (-21.2 dB) | ok (0.659%) |
| 1 | Mode |  | ok (-26.9 dB) | ok (0.579%) |
| 2 | Threshold |  | ok (-8.0 dB) | ok (0.065%) |
| 3 | Mix |  | ok (-11.5 dB) | ok (0.080%) |
| 4 | Output |  | ok (-0.6 dB) | ok (0.098%) |
| 5 | Slow On |  | ok (-11.5 dB) | ok (1.099%) |
| 6 | Slow Ratio |  | ok (-11.5 dB) | ok (0.086%) |
| 7 | Slow Attack |  | ok (-19.6 dB) | ok (0.096%) |
| 8 | Slow Release |  | ok (-43.9 dB) | ok (0.103%) |
| 9 | Slow Window |  | ok (-26.7 dB) | ok (0.732%) |
| 10 | Fast On | Fast Crest=0 | ok (-19.8 dB) | ok (1.727%) |
| 11 | Fast Crest |  | ok (-19.8 dB) | ok (0.104%) |
| 12 | Fast Ratio | random state 2 | CONDITIONAL (-9.6 dB) | ok (0.098%) |
| 13 | Fast Attack | random state 2 | CONDITIONAL (-22.6 dB) | ok (0.074%) |
| 14 | Fast Release | random state 2 | CONDITIONAL (-28.2 dB) | ok (0.114%) |
| 15 | Fast Lookahead | random state 2 | CONDITIONAL (-12.9 dB) | ok (0.111%) |
| 16 | Bypass |  | ok (-11.5 dB) | excused (0.030%) |
| 17 | Bypass |  | ok (-11.5 dB) | excused (0.354%) |
| 18 | Wet |  | ok (-11.5 dB) | excused (0.032%) |
| 19 | Delta |  | ok (-3.3 dB) | excused (0.058%) |
