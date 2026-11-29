# Plugin QA: CLAP: DualSone (OpenGrid)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | CLAP: DualSone (OpenGrid), 20 parameters |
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
| 0 | Detector |  | ok (-21.2 dB) | ok (0.492%) |
| 1 | Mode |  | ok (-26.9 dB) | ok (0.463%) |
| 2 | Threshold |  | ok (-8.0 dB) | ok (0.107%) |
| 3 | Mix |  | ok (-11.5 dB) | ok (0.184%) |
| 4 | Output |  | ok (-0.6 dB) | ok (0.120%) |
| 5 | Slow On |  | ok (-11.5 dB) | ok (0.986%) |
| 6 | Slow Ratio |  | ok (-11.5 dB) | ok (0.222%) |
| 7 | Slow Attack |  | ok (-19.6 dB) | ok (0.244%) |
| 8 | Slow Release |  | ok (-43.9 dB) | ok (0.254%) |
| 9 | Slow Window |  | ok (-26.7 dB) | ok (0.394%) |
| 10 | Fast On | Fast Crest=0 | ok (-19.8 dB) | ok (0.138%) |
| 11 | Fast Crest |  | ok (-19.8 dB) | ok (0.308%) |
| 12 | Fast Ratio | random state 2 | CONDITIONAL (-3.3 dB) | ok (0.234%) |
| 13 | Fast Attack | random state 2 | CONDITIONAL (-10.5 dB) | ok (0.278%) |
| 14 | Fast Release | random state 2 | CONDITIONAL (-21.6 dB) | ok (0.223%) |
| 15 | Fast Lookahead | random state 2 | CONDITIONAL (-3.7 dB) | ok (0.370%) |
| 16 | Input |  | ok (-0.6 dB) | ok (0.214%) |
| 17 | Bypass |  | ok (-11.5 dB) | excused (0.034%) |
| 18 | Wet |  | ok (-11.5 dB) | excused (0.035%) |
| 19 | Delta |  | ok (-3.3 dB) | excused (0.029%) |
