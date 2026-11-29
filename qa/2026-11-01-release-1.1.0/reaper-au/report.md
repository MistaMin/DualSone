# Plugin QA: AU: DualSone (OpenGrid)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | AU: DualSone (OpenGrid), 20 parameters |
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
| 0 | Mix |  | ok (-11.5 dB) | ok (0.183%) |
| 1 | Mode |  | ok (-26.9 dB) | ok (0.465%) |
| 2 | Slow Window |  | ok (-26.7 dB) | ok (0.387%) |
| 3 | Input |  | ok (-0.6 dB) | ok (0.192%) |
| 4 | Fast Attack | random state 1 | CONDITIONAL (-15.3 dB) | ok (0.248%) |
| 5 | Threshold |  | ok (-8.0 dB) | ok (0.111%) |
| 6 | Slow Release |  | ok (-43.9 dB) | ok (0.245%) |
| 7 | Slow Ratio |  | ok (-11.5 dB) | ok (0.219%) |
| 8 | Fast On | Fast Crest=0 | ok (-19.8 dB) | ok (1.601%) |
| 9 | Fast Release | random state 1 | CONDITIONAL (-12.4 dB) | ok (0.224%) |
| 10 | Detector |  | ok (-21.2 dB) | ok (0.509%) |
| 11 | Fast Lookahead | random state 1 | CONDITIONAL (-14.1 dB) | ok (0.365%) |
| 12 | Output |  | ok (-0.6 dB) | ok (0.140%) |
| 13 | Slow On |  | ok (-11.5 dB) | ok (1.006%) |
| 14 | Slow Attack |  | ok (-19.6 dB) | ok (0.270%) |
| 15 | Fast Crest |  | ok (-19.8 dB) | ok (0.303%) |
| 16 | Fast Ratio | random state 1 | CONDITIONAL (-11.5 dB) | ok (0.241%) |
| 17 | Bypass |  | ok (-11.5 dB) | excused (0.323%) |
| 18 | Wet |  | ok (-11.5 dB) | excused (0.036%) |
| 19 | Delta |  | ok (-3.3 dB) | excused (0.070%) |
