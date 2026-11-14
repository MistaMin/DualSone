# Plugin QA: VST3: DualSone

| Check | Status | Detail |
|---|---|---|
| loads | PASS | DualSone, 20 parameters |
| finite output | PASS | peak -5.6 dBFS |
| not silent | PASS | rms -16.6 dBFS |
| deterministic render | FAIL | repeat differs by -2.6 dB |
| editor opens | SKIPPED | visual checks disabled |
| every parameter changes the sound | PASS |  |
| state survives save and reopen | FAIL | Threshold (0.87 -> 0.875), Output (0.61 -> 0.604167), Slow Ratio (0.35 -> 0.427414), Fast Crest (0.2 -> 0.208333), Fast Ratio (0.57 -> 0.557041), Input (0.05 -> 0.0416667) |
| editor reopens | SKIPPED | headless: OpenGrid9 runs without an editor window |

| # | Parameter | Context | Audio | Visual |
|---|---|---|---|---|
| 0 | Detector |  | skipped (render not deterministic)  | -  |
| 1 | Mode |  | skipped (render not deterministic)  | -  |
| 2 | Threshold |  | skipped (render not deterministic)  | -  |
| 3 | Mix |  | skipped (render not deterministic)  | -  |
| 4 | Output |  | skipped (render not deterministic)  | -  |
| 5 | Slow On |  | skipped (render not deterministic)  | -  |
| 6 | Slow Ratio |  | skipped (render not deterministic)  | -  |
| 7 | Slow Attack |  | skipped (render not deterministic)  | -  |
| 8 | Slow Release |  | skipped (render not deterministic)  | -  |
| 9 | Slow Window |  | skipped (render not deterministic)  | -  |
| 10 | Fast On | Fast Crest=0 | skipped (render not deterministic)  | -  |
| 11 | Fast Crest |  | skipped (render not deterministic)  | -  |
| 12 | Fast Ratio |  | skipped (render not deterministic)  | -  |
| 13 | Fast Attack |  | skipped (render not deterministic)  | -  |
| 14 | Fast Release |  | skipped (render not deterministic)  | -  |
| 15 | Fast Lookahead |  | skipped (render not deterministic)  | -  |
| 16 | Input |  | skipped (render not deterministic)  | -  |
| 17 | Autogain |  | skipped (render not deterministic)  | -  |
| 18 | Delta |  | skipped (render not deterministic)  | -  |
| 19 | Bypass |  | skipped (render not deterministic)  | -  |
