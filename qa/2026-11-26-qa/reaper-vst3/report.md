# Plugin QA: VST3: DualSone (OpenGrid)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | VST3: DualSone (OpenGrid), 23 parameters |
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
| 0 | Detector |  | ok (-24.9 dB) | ok (0.504%) |
| 1 | Mode |  | ok (-22.6 dB) | ok (0.465%) |
| 2 | Threshold |  | ok (-9.1 dB) | ok (0.122%) |
| 3 | Mix |  | ok (-15.9 dB) | ok (0.010%) |
| 4 | Output |  | ok (-0.6 dB) | ok (0.113%) |
| 5 | Slow On |  | ok (-4.3 dB) | ok (0.018%) |
| 6 | Slow Ratio |  | ok (-15.9 dB) | ok (0.227%) |
| 7 | Slow Attack |  | ok (-19.8 dB) | ok (0.191%) |
| 8 | Slow Release | random state 1 | CONDITIONAL (-49.2 dB) | ok (0.164%) |
| 9 | Slow Window |  | ok (-28.0 dB) | ok (0.399%) |
| 10 | Fast On | Fast Crest=0 | ok (-22.3 dB) | ok (0.138%) |
| 11 | Fast Crest |  | ok (-22.3 dB) | ok (0.299%) |
| 12 | Fast Ratio | random state 1 | CONDITIONAL (-49.2 dB) | ok (0.238%) |
| 13 | Fast Attack | random state 1 | CONDITIONAL (-49.2 dB) | ok (0.163%) |
| 14 | Fast Release | random state 1 | CONDITIONAL (-49.2 dB) | ok (0.228%) |
| 15 | Fast Lookahead | random state 1 | CONDITIONAL (-49.2 dB) | ok (0.032%) |
| 16 | Input |  | ok (-0.7 dB) | ok (0.137%) |
| 17 | Autogain |  | ok (-0.6 dB) | ok (0.174%) |
| 18 | Delta |  | ok (-5.9 dB) | ok (0.163%) |
| 19 | Bypass |  | ok (-15.9 dB) | excused (0.035%) |
| 20 | Bypass |  | ok (-15.9 dB) | excused (0.329%) |
| 21 | Wet |  | ok (-15.9 dB) | excused (0.035%) |
| 22 | Delta |  | ok (-3.5 dB) | ok (0.035%) |
