# Plugin QA: VST3: Dual Loudness Comp (MinComp)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | VST3: Dual Loudness Comp (MinComp), 20 parameters |
| finite output | PASS | peak -4.6 dBFS |
| not silent | PASS | rms -16.6 dBFS |
| deterministic render | PASS | repeat differs by -240.0 dB |
| editor opens | PASS | 1000x689, 0.0% animates by itself |
| every parameter is shown in the GUI | FAIL | Detector, Mode, Threshold, Mix, Output, Slow On, Slow Ratio, Slow Attack, Slow Release, Slow Window, Fast On, Fast Crest, Fast Ratio, Fast Attack, Fast Release, Fast Lookahead |
| state survives save and reopen | PASS |  |
| editor reopens | PASS | 5 close/open cycles |

| # | Parameter | Context | Audio | Visual |
|---|---|---|---|---|
| 0 | Detector |  | -  | NOT SHOWN (0.000%) |
| 1 | Mode |  | -  | NOT SHOWN (0.000%) |
| 2 | Threshold |  | -  | NOT SHOWN (0.000%) |
| 3 | Mix |  | -  | NOT SHOWN (0.000%) |
| 4 | Output |  | -  | NOT SHOWN (0.000%) |
| 5 | Slow On |  | -  | NOT SHOWN (0.000%) |
| 6 | Slow Ratio |  | -  | NOT SHOWN (0.000%) |
| 7 | Slow Attack |  | -  | NOT SHOWN (0.000%) |
| 8 | Slow Release |  | -  | NOT SHOWN (0.000%) |
| 9 | Slow Window |  | -  | NOT SHOWN (0.000%) |
| 10 | Fast On | Fast Crest=0 | -  | NOT SHOWN (0.000%) |
| 11 | Fast Crest |  | -  | NOT SHOWN (0.000%) |
| 12 | Fast Ratio |  | -  | NOT SHOWN (0.000%) |
| 13 | Fast Attack |  | -  | NOT SHOWN (0.000%) |
| 14 | Fast Release |  | -  | NOT SHOWN (0.000%) |
| 15 | Fast Lookahead |  | -  | NOT SHOWN (0.000%) |
| 16 | Bypass |  | -  | excused (0.000%) |
| 17 | Bypass |  | -  | excused (0.006%) |
| 18 | Wet |  | -  | excused (0.000%) |
| 19 | Delta |  | -  | excused (0.000%) |
