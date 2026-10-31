# ADR-003: Visual sweep runs in-process, not in REAPER

Status: accepted
Date and owner: 2026-10-31, engineering
Source / dependency / binary identity (ledger ids): I3; claim C9

## Problem and constraints
REAPER's visual sweep (does each parameter change the editor?) was unreliable for the JUCE VST3 after offline renders
in a hidden test instance with no audio device.

## Options considered
1. Loosen the REAPER check: rejected (rule 8, never weaken a check).
2. Run the same sweep in-process against the real editor in all four looks.

## Experiment and evidence
Root cause traced to the VST3 wrapper's playing-state latch without an audio device. The in-process sweep passes
16 parameters x 4 looks (C9). REAPER still checks load, render, audio sweep, state, editor open and reopen.

## Acceptance criteria and result
Every parameter has a visible control in every look: met, offscreen.

## Decision and scope
Visual coverage is the in-process sweep. REAPER's visual column is informational for VST3.

## Consequences and known limits
Rendered, not interacted: a person or computer-use run in a host is still needed for interaction.

## Revisit conditions
A REAPER test instance with a working (null) audio device.
