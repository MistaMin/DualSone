# Plugin QA: AU: DualSone

| Check | Status | Detail |
|---|---|---|
| loads | PASS | DualSone, 19 parameters |
| finite output | PASS | peak -5.6 dBFS |
| not silent | PASS | rms -16.6 dBFS |
| deterministic render | PASS | repeat differs by -240.0 dB |
| editor opens | SKIPPED | visual checks disabled |
| every parameter changes the sound | PASS |  |
| state survives save and reopen | PASS |  |
| editor reopens | SKIPPED | headless: OpenGrid9 runs without an editor window |

| # | Parameter | Context | Audio | Visual |
|---|---|---|---|---|
| 0 | Mix |  | ok (-16.1 dB) | -  |
| 1 | Mode |  | ok (-25.2 dB) | -  |
| 2 | Delta |  | ok (-5.7 dB) | -  |
| 3 | Slow Window |  | ok (-27.6 dB) | -  |
| 4 | Input |  | ok (17.3 dB) | -  |
| 5 | Fast Attack |  | ok (-27.6 dB) | -  |
| 6 | Threshold |  | ok (-11.0 dB) | -  |
| 7 | Slow Release |  | ok (-27.6 dB) | -  |
| 8 | Slow Ratio |  | ok (-16.4 dB) | -  |
| 9 | Fast On | Fast Crest=0 | ok (-19.2 dB) | -  |
| 10 | Fast Release |  | ok (-27.5 dB) | -  |
| 11 | Detector |  | ok (-25.4 dB) | -  |
| 12 | Fast Lookahead |  | ok (-27.0 dB) | -  |
| 13 | Output |  | ok (17.8 dB) | -  |
| 14 | Slow On |  | ok (-16.4 dB) | -  |
| 15 | Autogain |  | ok (-17.7 dB) | -  |
| 16 | Slow Attack |  | ok (-19.0 dB) | -  |
| 17 | Fast Crest |  | ok (-22.6 dB) | -  |
| 18 | Fast Ratio |  | ok (-26.8 dB) | -  |
