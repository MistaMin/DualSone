# ADR-002: Parameter lookup by StringRef kept on the audio thread

Status: accepted
Date and owner: 2026-10-31, engineering
Source / dependency / binary identity (ledger ids): I3; claims C1, C6

## Problem and constraints
`params::Reader` calls `getRawParameterValue(id)` for 16 parameters per block. The review flagged it as a possible
allocation on the audio thread.

## Options considered
1. Cache `std::atomic<float>*` per parameter at construction.
2. Keep the lookup: `getRawParameterValue` takes a `juce::StringRef` (no copy) and the adapter map lookup does not allocate.

## Experiment and evidence
C1: an operator new/delete counter around processBlock and processBlockBypassed, 400 blocks with parameter changes:
0 allocations. C6: whole callback 0.8 % of real time at 48 kHz / 64.

## Acceptance criteria and result
Zero allocations: met. CPU: the lookup is a small part of an already small callback.

## Decision and scope
Keep the lookup; no change to the sound or the code. Caching stays an option if profiling ever shows it.

## Consequences and known limits
The allocation test guards it: a future change that allocates fails C1.

## Revisit conditions
A profile in which parameter reads exceed 5 % of the callback.
