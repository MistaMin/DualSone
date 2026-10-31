# Scope ledger: modes and artifact-free behaviour (2026-10-31)

Request: add a mode where the second compressor depends on the first (the first being the fast
engine), a mode where the fast engine does more of the work, and a Mix mode in between. Stated
objective: an artifact-free, linear, smooth compressor that works on any signal.

| # | Item | Code | GUI | Evidence | Status |
|---|---|---|---|---|---|
| 1 | Series mode (fast → slow) | core: series lane | Main → Mode | core: slow GR −8.0 vs −10.1 dB parallel on transient material; equal with fast off | verified |
| 2 | Fast-led mode | core: level lane | Mode | core: fast share 87 % vs 0 % on steady loud noise; music 63–65 % on loud tracks | verified |
| 3 | Mix mode between them | weights 0.5/0.5 | Mode | core: both engines strictly between; music share 37–42 % | verified |
| 4 | Mode switching smooth | weight glide 50 ms | – | core: max step 0.016 dB/sample switching every 43 ms (static 0.056) | verified |
| 5 | Parallel unchanged | lanes | – | slow gain trace bit-identical to e835698 over 882k samples | verified |
| 6 | No distortion on steady tones, any frequency | 20 ms ripple hold | – | core: worst THD+N −146.8 dB, 20 Hz–15 kHz, all modes, K/RMS, 0.5/10 ms attack; old core −24 dB at 20 Hz | verified |
| 7 | Bit-exact below threshold, all modes | – | – | core | verified |
| 8 | Never late, all modes | – | – | core | verified |
| 9 | NaN/inf input recovers | detector guard | – | core | verified |
| 10 | Parameter has a control, state, latency | registry | Mode combo | plugin tests 16/16; editor.png | verified |
| 11 | AU validates | bundle | – | auval.log | see log |
| 12 | Music in every mode | dlc_render | – | report.html, stats/ | verified (offline) |
| 13 | DAW host test (REAPER) | – | – | next step, as agreed | SKIPPED |
| 14 | Listening | – | – | renders/ (gitignored) | needs the user |

## Changes in behaviour

- Latency 35 → 45 ms (ripple hold, split either side of each event to keep the envelope symmetric).
- The fast plateau after a transient is 10 ms longer; release starts 10 ms later than before.
- CPU roughly doubles (three slow lanes, two fast lanes always running): renders at ~100–170× realtime.

## Test changes (with reasons)

- Distortion test runs 12 s per tone: at 6 s the leveller is still settling and its gain drift reads as
  −72 dB THD+N even with the fast engine off. The −100 dB limit is unchanged.
- Latency and lookahead-0 expectations include the ripple hold.
