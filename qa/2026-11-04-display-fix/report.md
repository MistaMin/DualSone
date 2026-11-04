# Plugin QA: VST3: DualSone (OpenGrid)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | VST3: DualSone (OpenGrid), 21 parameters |
| finite output | PASS | peak -4.2 dBFS |
| not silent | PASS | rms -16.6 dBFS |
| deterministic render | PASS | repeat differs by -240.0 dB |
| editor opens | PASS | 1522x1032, 0.0% animates by itself |
| every parameter changes the sound | PASS |  |
| every parameter is shown in the GUI | PASS |  |
| state survives save and reopen | PASS |  |
| editor reopens | PASS | 5 close/open cycles |

| # | Parameter | Context | Audio | Visual |
|---|---|---|---|---|
| 8 | Slow Release | random state 3 | CONDITIONAL (-78.7 dB) | ok (0.227%) |
