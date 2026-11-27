# Plugin QA: AU: DualSone (OpenGrid)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | AU: DualSone (OpenGrid), 22 parameters |
| finite output | PASS | peak -4.6 dBFS |
| not silent | PASS | rms -16.6 dBFS |
| deterministic render | PASS | repeat differs by -240.0 dB |
| editor opens | PASS | 1000x689, 0.0% animates by itself |
| every parameter changes the sound | PASS |  |
| every parameter is shown in the GUI | PASS |  |
| state survives save and reopen | PASS |  |
| editor reopens | PASS | 5 close/open cycles |

| # | Parameter | Context | Audio | Visual |
|---|---|---|---|---|
| 0 | Mix |  | ok (-15.9 dB) | ok (0.181%) |
| 1 | Mode |  | ok (-22.6 dB) | ok (0.467%) |
| 2 | Delta |  | ok (-5.9 dB) | ok (0.143%) |
| 3 | Slow Window |  | ok (-25.3 dB) | ok (0.393%) |
| 4 | Input |  | ok (-0.7 dB) | ok (0.125%) |
| 5 | Fast Attack |  | ok (-0.6 dB) | ok (0.257%) |
| 6 | Threshold |  | ok (-9.1 dB) | ok (0.112%) |
| 7 | Slow Release | random state 1 | CONDITIONAL (-27.7 dB) | ok (0.253%) |
| 8 | Slow Ratio |  | ok (-15.9 dB) | ok (0.222%) |
| 9 | Fast On | Fast Crest=0 | ok (-22.3 dB) | ok (2.734%) |
| 10 | Fast Release | random state 1 | CONDITIONAL (-27.7 dB) | ok (0.228%) |
| 11 | Detector |  | ok (-24.9 dB) | ok (0.525%) |
| 12 | Fast Lookahead | random state 1 | CONDITIONAL (-27.7 dB) | ok (0.365%) |
| 13 | Output |  | ok (-0.6 dB) | ok (0.138%) |
| 14 | Slow On |  | ok (-4.3 dB) | ok (1.706%) |
| 15 | Autogain |  | ok (-18.1 dB) | ok (0.174%) |
| 16 | Slow Attack |  | ok (-19.8 dB) | ok (0.269%) |
| 17 | Fast Crest |  | ok (-22.3 dB) | ok (0.308%) |
| 18 | Fast Ratio | random state 1 | CONDITIONAL (-27.7 dB) | ok (0.246%) |
| 19 | Bypass |  | ok (-15.9 dB) | excused (0.324%) |
| 20 | Wet |  | ok (-15.9 dB) | excused (0.037%) |
| 21 | Delta |  | ok (-3.5 dB) | ok (0.070%) |
