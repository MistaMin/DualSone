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
| 0 | Detector |  | ok (-21.2 dB) | ok (0.676%) |
| 1 | Mode |  | ok (-26.9 dB) | ok (0.593%) |
| 2 | Threshold |  | ok (-8.0 dB) | ok (0.066%) |
| 3 | Mix |  | ok (-11.5 dB) | ok (0.088%) |
| 4 | Output |  | ok (-0.6 dB) | ok (0.092%) |
| 5 | Slow On |  | ok (-11.5 dB) | ok (1.109%) |
| 6 | Slow Ratio |  | ok (-11.5 dB) | ok (0.087%) |
| 7 | Slow Attack |  | ok (-19.6 dB) | ok (0.097%) |
| 8 | Slow Release |  | ok (-43.9 dB) | ok (0.104%) |
| 9 | Slow Window |  | ok (-26.7 dB) | ok (0.518%) |
| 10 | Fast On | Fast Crest=0 | ok (-19.8 dB) | ok (1.744%) |
| 11 | Fast Crest |  | ok (-19.8 dB) | ok (0.099%) |
| 12 | Fast Ratio | random state 2 | CONDITIONAL (-9.6 dB) | ok (0.093%) |
| 13 | Fast Attack | random state 2 | CONDITIONAL (-22.6 dB) | ok (0.082%) |
| 14 | Fast Release | random state 2 | CONDITIONAL (-28.2 dB) | ok (0.109%) |
| 15 | Fast Lookahead | random state 2 | CONDITIONAL (-12.9 dB) | ok (0.112%) |
| 16 | Bypass |  | ok (-11.5 dB) | excused (0.030%) |
| 17 | Bypass |  | ok (-11.5 dB) | excused (0.356%) |
| 18 | Wet |  | ok (-11.5 dB) | excused (0.033%) |
| 19 | Delta |  | ok (-3.3 dB) | excused (0.033%) |
