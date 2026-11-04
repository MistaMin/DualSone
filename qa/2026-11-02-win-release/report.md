# Plugin QA: VST3: DualSone

| Check | Status | Detail |
|---|---|---|
| loads | PASS | VST3: DualSone (OpenGrid), 21 parameters |
| finite output | PASS | peak -4.2 dBFS |
| not silent | PASS | rms -16.6 dBFS |
| deterministic render | PASS | repeat differs by -240.0 dB |
| editor opens | PASS | 1015x688, 0.0% animates by itself |
| every parameter changes the sound | PASS |  |
| every parameter is shown in the GUI | PASS |  |
| state survives save and reopen | PASS |  |
| editor reopens | PASS | 5 close/open cycles |

| # | Parameter | Context | Audio | Visual |
|---|---|---|---|---|
| 0 | Detector |  | ok (-24.4 dB) | ok (1.455%) |
| 1 | Mode |  | ok (-22.3 dB) | ok (1.514%) |
| 2 | Threshold |  | ok (-8.8 dB) | ok (0.514%) |
| 3 | Mix |  | ok (-15.8 dB) | ok (0.014%) |
| 4 | Output |  | ok (-0.6 dB) | ok (0.273%) |
| 5 | Slow On |  | ok (-15.8 dB) | ok (0.327%) |
| 6 | Slow Ratio |  | ok (-15.8 dB) | ok (0.422%) |
| 7 | Slow Attack |  | ok (-19.7 dB) | ok (0.032%) |
| 8 | Slow Release | random state 3 | CONDITIONAL (-78.7 dB) | ok (0.294%) |
| 9 | Slow Window |  | ok (-27.8 dB) | ok (0.013%) |
| 10 | Fast On | random state 1 | CONDITIONAL (-55.4 dB) | ok (0.827%) |
| 11 | Fast Crest |  | ok (-22.3 dB) | ok (0.283%) |
| 12 | Fast Ratio | random state 2 | CONDITIONAL (-3.1 dB) | ok (0.327%) |
| 13 | Fast Attack | random state 2 | CONDITIONAL (-10.4 dB) | ok (0.128%) |
| 14 | Fast Release | random state 2 | CONDITIONAL (-20.3 dB) | ok (0.013%) |
| 15 | Fast Lookahead | random state 2 | CONDITIONAL (-3.9 dB) | ok (0.273%) |
| 16 | Input |  | ok (-0.6 dB) | ok (1.047%) |
| 17 | Bypass |  | ok (-15.8 dB) | ok (0.839%) |
| 18 | Bypass |  | ok (-15.8 dB) | ok (0.418%) |
| 19 | Wet |  | ok (-15.8 dB) | ok (0.273%) |
| 20 | Delta |  | ok (-3.2 dB) | ok (0.128%) |
