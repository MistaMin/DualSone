# ADR-001: Digital loudness compressor, no circuit model

Status: accepted
Date and owner: 2026-10-31, Marcos
Source / dependency / binary identity (ledger ids): I3, I4

## Problem and constraints
The skill's rule 4 ("the analogue circuit is the DSP") and phases 1, 3 and 4 assume a modelled circuit. This product's
brief is the opposite: a phase-clean, artefact-free loudness compressor that adds nothing below threshold.

## Options considered
1. Model a hardware compressor: rejected, it contradicts the brief (colour, phase shift).
2. Delay times gain, sidechain-only detector (BS.1770 K-weighting, two engines): chosen.

## Experiment and evidence
C3 (impulse unchanged, delayed by the reported latency), C4 (steady-tone THD -160 dB), core tests (bit-exact null below
threshold, envelope symmetry, never-late).

## Acceptance criteria and result
Runtime and measurement criteria met (C1-C6, C8, C9). Sound acceptance (C7) is open with the owner.

## Decision and scope
Rule 4 and phases 1, 3 and 4 (reference, linear circuit, nonlinear parts) do not apply. Phase 5 (dynamics) and 6
(lifecycle) apply in full.

## Consequences and known limits
No SPICE reference, no fit/holdout split in the circuit sense; "fit" claims here are measurements against the design
targets. Music behaviour lives in qa/2026-10-31-music.

## Revisit conditions
If a coloured or "analogue" mode is ever requested, it needs its own brief and reference.
