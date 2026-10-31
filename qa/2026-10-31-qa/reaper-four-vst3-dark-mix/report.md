# Plugin QA: VST3: Dual Loudness Comp (MinComp)

| Check | Status | Detail |
|---|---|---|
| loads | PASS | VST3: Dual Loudness Comp (MinComp), 20 parameters |
| finite output | PASS | peak -4.7 dBFS |
| not silent | PASS | rms -17.2 dBFS |
| deterministic render | PASS | repeat differs by -240.0 dB |
| editor opens | PASS | 1000x689, 0.0% animates by itself |
| every parameter changes the sound | PASS |  |
| every parameter is shown in the GUI | FAIL | Mix |
| state survives save and reopen | PASS |  |
| editor reopens | PASS | 5 close/open cycles |

| # | Parameter | Context | Audio | Visual |
|---|---|---|---|---|
| 3 | Mix |  | ok (-11.5 dB) | NOT SHOWN (0.002%) |
