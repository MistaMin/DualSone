# Plugin QA: VST3: DualSone (OpenGrid)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | VST3: DualSone (OpenGrid), 21 parameters |
| finite output | PASS | peak -4.7 dBFS |
| not silent | PASS | rms -17.2 dBFS |
| deterministic render | PASS | repeat differs by -240.0 dB |
| editor opens | PASS | 1000x689, 0.0% animates by itself |
| every parameter is shown in the GUI | PASS |  |
| state survives save and reopen | PASS |  |
| editor reopens | PASS | 5 close/open cycles |

| # | Parameter | Context | Audio | Visual |
|---|---|---|---|---|
| 0 | Detector |  | -  | ok (0.486%) |
| 1 | Mode |  | -  | ok (0.452%) |
| 2 | Threshold |  | -  | ok (0.102%) |
| 3 | Mix |  | -  | ok (0.178%) |
| 4 | Output |  | -  | ok (0.112%) |
| 5 | Slow On |  | -  | ok (0.985%) |
| 6 | Slow Ratio |  | -  | ok (0.207%) |
| 7 | Slow Attack |  | -  | ok (0.237%) |
| 8 | Slow Release |  | -  | ok (0.240%) |
| 9 | Slow Window |  | -  | ok (0.380%) |
| 10 | Fast On | Fast Crest=0 | -  | ok (1.617%) |
| 11 | Fast Crest |  | -  | ok (0.269%) |
| 12 | Fast Ratio |  | -  | ok (0.207%) |
| 13 | Fast Attack |  | -  | ok (0.248%) |
| 14 | Fast Release |  | -  | ok (0.196%) |
| 15 | Fast Lookahead |  | -  | ok (0.345%) |
| 16 | Input |  | -  | ok (0.112%) |
| 17 | Bypass |  | -  | excused (0.000%) |
| 18 | Bypass |  | -  | excused (0.006%) |
| 19 | Wet |  | -  | excused (0.000%) |
| 20 | Delta |  | -  | excused (0.000%) |
