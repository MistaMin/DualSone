# Plugin QA: LV2: DualSone

| Check | Status | Detail |
|---|---|---|
| loads | PASS | DualSone, 2 parameters |
| finite output | PASS | peak -8.2 dBFS |
| not silent | PASS | rms -18.4 dBFS |
| deterministic render | FAIL | repeat differs by -42.6 dB |
| editor opens | SKIPPED | visual checks disabled |
| every parameter changes the sound | PASS |  |
| state survives save and reopen | PASS |  |
| editor reopens | SKIPPED | headless: OpenGrid9 runs without an editor window |

| # | Parameter | Context | Audio | Visual |
|---|---|---|---|---|
| 1 | Free Wheeling |  | skipped (render not deterministic)  | -  |
| 2 | Enabled |  | skipped (render not deterministic)  | -  |
