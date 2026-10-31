# Plugin QA: VST3: Dual Loudness Comp (MinComp)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | VST3: Dual Loudness Comp (MinComp), 20 parameters |
| finite output | PASS | peak -4.7 dBFS |
| not silent | PASS | rms -17.2 dBFS |
| deterministic render | PASS | repeat differs by -240.0 dB |
| editor opens | PASS | 1000x689, 0.0% animates by itself |
| every parameter changes the sound | PASS |  |
| every parameter is shown in the GUI | FAIL | Mix |
| state survives save and reopen | PASS |  |
| editor reopens | PASS | 5 close/open cycles |

| # | Parameter | Context | Audio | Visual |
|---|---|---|---|---|
| 0 | Detector |  | ok (-21.2 dB) | ok (1.080%) |
| 1 | Mode |  | ok (-26.9 dB) | ok (1.375%) |
| 2 | Threshold |  | ok (-8.0 dB) | ok (0.511%) |
| 3 | Mix |  | ok (-11.5 dB) | NOT SHOWN (0.003%) |
| 4 | Output |  | ok (-0.6 dB) | ok (0.744%) |
| 5 | Slow On |  | ok (-4.4 dB) | ok (0.568%) |
| 6 | Slow Ratio |  | ok (-11.5 dB) | ok (0.873%) |
| 7 | Slow Attack |  | ok (-19.6 dB) | ok (0.872%) |
| 8 | Slow Release |  | ok (-43.9 dB) | ok (0.180%) |
| 9 | Slow Window |  | ok (-44.1 dB) | ok (0.444%) |
| 10 | Fast On | Fast Crest=0 | ok (-19.8 dB) | ok (0.273%) |
| 11 | Fast Crest |  | ok (-19.8 dB) | ok (0.369%) |
| 12 | Fast Ratio | random state 2 | CONDITIONAL (-9.6 dB) | ok (0.705%) |
| 13 | Fast Attack | random state 2 | CONDITIONAL (-32.6 dB) | ok (0.159%) |
| 14 | Fast Release | random state 2 | CONDITIONAL (-20.7 dB) | ok (0.228%) |
| 15 | Fast Lookahead | random state 2 | CONDITIONAL (-15.0 dB) | ok (0.028%) |
| 16 | Bypass |  | ok (-11.5 dB) | excused (0.184%) |
| 17 | Bypass |  | ok (-11.5 dB) | excused (0.359%) |
| 18 | Wet |  | ok (-11.5 dB) | excused (0.028%) |
| 19 | Delta |  | ok (-3.3 dB) | excused (0.063%) |
