# Plugin QA: VST3: DualSone (OpenGrid)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | VST3: DualSone (OpenGrid), 21 parameters |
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
| 0 | Detector |  | ok (-21.2 dB) | ok (0.845%) |
| 1 | Mode |  | ok (-26.9 dB) | ok (0.951%) |
| 2 | Threshold |  | ok (-8.0 dB) | ok (0.507%) |
| 3 | Mix |  | ok (-11.5 dB) | NOT SHOWN (0.003%) |
| 4 | Output |  | ok (-0.6 dB) | ok (1.355%) |
| 5 | Slow On |  | ok (-4.4 dB) | ok (0.009%) |
| 6 | Slow Ratio |  | ok (-11.5 dB) | ok (0.701%) |
| 7 | Slow Attack |  | ok (-19.6 dB) | ok (0.318%) |
| 8 | Slow Release |  | ok (-43.9 dB) | ok (0.155%) |
| 9 | Slow Window |  | ok (-26.7 dB) | ok (0.853%) |
| 10 | Fast On | Fast Crest=0 | ok (-19.8 dB) | ok (0.803%) |
| 11 | Fast Crest |  | ok (-19.8 dB) | ok (0.829%) |
| 12 | Fast Ratio | random state 1 | CONDITIONAL (-16.5 dB) | ok (0.234%) |
| 13 | Fast Attack | random state 1 | CONDITIONAL (-16.5 dB) | ok (0.719%) |
| 14 | Fast Release | random state 1 | CONDITIONAL (-16.5 dB) | ok (0.223%) |
| 15 | Fast Lookahead | random state 1 | CONDITIONAL (-16.5 dB) | ok (0.028%) |
| 16 | Input |  | ok (-0.7 dB) | ok (1.417%) |
| 17 | Bypass |  | ok (-0.6 dB) | excused (0.197%) |
| 18 | Bypass |  | ok (-11.5 dB) | excused (0.323%) |
| 19 | Wet |  | ok (-11.5 dB) | excused (0.110%) |
| 20 | Delta |  | ok (-3.3 dB) | excused (0.542%) |
