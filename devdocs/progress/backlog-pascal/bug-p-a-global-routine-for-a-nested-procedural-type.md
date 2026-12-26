---
summary: "f := @GlobalRoutine and Apply(@GlobalRoutine) are refused when the type is `is nested`; fpc takes them"
type: bug
prio: 30
track: P
---

The value is called with a leading frame pointer, which a global routine does not
have: it needs a small routine that drops it. A nested routine without captures
gets the parameter when a nested type was declared above it. Bare names (no @) in
mode delphi are open as well.
