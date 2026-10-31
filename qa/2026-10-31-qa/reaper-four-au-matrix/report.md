# Plugin QA: AU: Dual Loudness Comp (MinComp)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | AU: Dual Loudness Comp (MinComp), 19 parameters |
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
| 0 | Mix |  | ok (-11.5 dB) | ok (0.186%) |
| 1 | Mode |  | ok (-26.9 dB) | ok (0.678%) |
| 2 | Slow Window |  | ok (-35.1 dB) | ok (0.505%) |
| 3 | Fast Attack | random state 2 | CONDITIONAL (-25.0 dB) | ok (0.558%) |
| 4 | Threshold |  | ok (-8.0 dB) | ok (0.395%) |
| 5 | Slow Release |  | ok (-43.9 dB) | ok (0.387%) |
| 6 | Slow Ratio |  | ok (-11.5 dB) | ok (0.395%) |
| 7 | Fast On | Fast Crest=0 | ok (-19.8 dB) | ok (1.373%) |
| 8 | Fast Release | random state 2 | CONDITIONAL (-25.0 dB) | ok (0.353%) |
| 9 | Detector |  | ok (-21.2 dB) | ok (0.884%) |
| 10 | Fast Lookahead | random state 2 | CONDITIONAL (-25.0 dB) | ok (0.911%) |
| 11 | Output |  | ok (-0.6 dB) | ok (0.639%) |
| 12 | Slow On |  | ok (-4.4 dB) | ok (1.202%) |
| 13 | Slow Attack |  | ok (-19.6 dB) | ok (0.291%) |
| 14 | Fast Crest |  | ok (-19.8 dB) | ok (0.191%) |
| 15 | Fast Ratio | random state 2 | CONDITIONAL (-19.6 dB) | ok (0.156%) |
| 16 | Bypass |  | ok (-11.5 dB) | excused (0.876%) |
| 17 | Wet |  | ok (-11.5 dB) | excused (0.237%) |
| 18 | Delta |  | ok (-3.3 dB) | excused (0.688%) |
