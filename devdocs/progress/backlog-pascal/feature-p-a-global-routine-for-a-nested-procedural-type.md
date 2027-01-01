---
summary: "`@GlobalRoutine` for a type `is nested` is refused; fpc takes it"
type: feature
prio: 30
track: P
status: open
---
# A global routine for a nested procedural type

The value is called with a frame pointer in front, which a global routine does not have. It needs a
small routine that drops it, or a mark in the type's signature so that a call with a nil frame
passes none (fpc's way; a call cannot tell `is nested` from `of object` now, where a nil Self has
to be passed). Work-around: a nested routine that calls the global one. Bare names (no @) in mode
delphi are open as well.

It was accepted and crashed until 2027-01-01
(bug-p-a-routine-address-for-a-method-pointer-is-accepted).
