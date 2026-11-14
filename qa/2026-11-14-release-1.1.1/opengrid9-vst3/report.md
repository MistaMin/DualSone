# Plugin QA: VST3: DualSone

| Check | Status | Detail |
|---|---|---|
| loads | PASS | DualSone, 20 parameters |
| finite output | PASS | peak -5.6 dBFS |
| not silent | PASS | rms -16.6 dBFS |
| deterministic render | PASS | repeat differs by -240.0 dB |
| editor opens | SKIPPED | visual checks disabled |
| every parameter changes the sound | PASS |  |
| state survives save and reopen | FAIL | Threshold (0.87 -> 0.875), Output (0.61 -> 0.604167), Slow Ratio (0.35 -> 0.427414), Fast Crest (0.2 -> 0.208333), Fast Ratio (0.57 -> 0.557041), Input (0.05 -> 0.0416667) |
| editor reopens | SKIPPED | headless: OpenGrid9 runs without an editor window |

| # | Parameter | Context | Audio | Visual |
|---|---|---|---|---|
| 0 | Detector |  | ok (-25.6 dB) | -  |
| 1 | Mode |  | ok (-25.2 dB) | -  |
| 2 | Threshold |  | ok (-10.6 dB) | -  |
| 3 | Mix |  | ok (-16.1 dB) | -  |
| 4 | Output |  | ok (17.8 dB) | -  |
| 5 | Slow On |  | ok (-16.1 dB) | -  |
| 6 | Slow Ratio |  | ok (-16.1 dB) | -  |
| 7 | Slow Attack |  | ok (-19.9 dB) | -  |
| 8 | Slow Release |  | ok (-78.7 dB) | -  |
| 9 | Slow Window |  | ok (-27.6 dB) | -  |
| 10 | Fast On | Fast Crest=0 | ok (-23.8 dB) | -  |
| 11 | Fast Crest |  | ok (-24.7 dB) | -  |
| 12 | Fast Ratio |  | ok (-78.7 dB) | -  |
| 13 | Fast Attack |  | ok (-78.7 dB) | -  |
| 14 | Fast Release |  | ok (-78.7 dB) | -  |
| 15 | Fast Lookahead |  | ok (-78.7 dB) | -  |
| 16 | Input |  | ok (17.3 dB) | -  |
| 17 | Autogain |  | ok (-18.5 dB) | -  |
| 18 | Delta |  | ok (-5.7 dB) | -  |
| 19 | Bypass |  | ok (-16.1 dB) | -  |
