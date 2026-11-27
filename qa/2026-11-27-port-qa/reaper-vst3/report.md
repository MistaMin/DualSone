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
| 0 | Detector |  | ok (-24.9 dB) | ok (1.033%) |
| 1 | Mode |  | ok (-22.6 dB) | ok (0.994%) |
| 2 | Threshold |  | ok (-9.1 dB) | ok (0.646%) |
| 3 | Mix |  | ok (-15.9 dB) | ok (0.719%) |
| 4 | Output |  | ok (-0.6 dB) | ok (0.655%) |
| 5 | Slow On |  | ok (-15.9 dB) | ok (0.934%) |
| 6 | Slow Ratio |  | ok (-15.9 dB) | ok (0.742%) |
| 7 | Slow Attack |  | ok (-19.8 dB) | ok (0.666%) |
| 8 | Slow Release |  | ok (-7.7 dB) | ok (0.686%) |
| 9 | Slow Window |  | ok (-7.7 dB) | ok (0.751%) |
| 10 | Fast On | Fast Crest=0 | ok (-22.3 dB) | ok (1.805%) |
| 11 | Fast Crest |  | ok (-22.3 dB) | ok (0.811%) |
| 12 | Fast Ratio | random state 2 | CONDITIONAL (-5.9 dB) | ok (0.742%) |
| 13 | Fast Attack | random state 2 | CONDITIONAL (-27.6 dB) | ok (0.795%) |
| 14 | Fast Release |  | ok (-7.7 dB) | ok (0.750%) |
| 15 | Fast Lookahead | random state 2 | CONDITIONAL (-19.3 dB) | ok (0.889%) |
| 16 | Input |  | ok (-0.7 dB) | ok (0.655%) |
| 17 | Autogain |  | ok (-18.1 dB) | ok (0.671%) |
| 18 | Delta |  | ok (-5.9 dB) | ok (0.661%) |
| 19 | Bypass |  | ok (-15.9 dB) | excused (0.535%) |
| 20 | Bypass |  | ok (-4.3 dB) | excused (0.829%) |
| 21 | Wet |  | ok (-15.9 dB) | excused (0.537%) |
| 22 | Delta |  | ok (-3.5 dB) | ok (0.570%) |
