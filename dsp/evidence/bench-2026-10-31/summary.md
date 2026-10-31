| Case | Rate | Block | Deadline ms | Reference ms | Candidate ms | Speedup | Candidate / deadline | Missed (R/C) |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| 44k1-32-mix | 44100 | 32 | 0.726 | - | 0.0057 | - | 0.8 % | -/0 |
| 48k-64-par | 48000 | 64 | 1.333 | - | 0.0108 | - | 0.8 % | -/0 |
| 48k-512-mix | 48000 | 512 | 10.667 | - | 0.0810 | - | 0.8 % | -/0 |
| 96k-128-mix | 96000 | 128 | 1.333 | - | 0.0209 | - | 1.6 % | -/0 |
| 192k-1024-mix | 192000 | 1024 | 5.333 | - | 0.1617 | - | 3.0 % | -/0 |

Executables (sha256): C b84500e828e52e29
Machine: macOS-15.7.5-arm64-arm-64bit-Mach-O. Order: CCC. Process CPU, not callback wall time; denominators stated per column.
Not covered: other machines, DAW scheduling, rare-glitch rate beyond the measured blocks.
