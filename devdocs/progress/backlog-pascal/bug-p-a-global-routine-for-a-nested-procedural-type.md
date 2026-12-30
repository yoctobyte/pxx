---
summary: "f := @GlobalRoutine and Apply(@GlobalRoutine) crash or are refused when the type is `is nested`; fpc takes them"
type: bug
prio: 50
track: P
---

The value is called with a leading frame pointer, which a global routine does not
have: it needs a small routine that drops it. A nested routine without captures
gets the parameter when a nested type was declared above it. Bare names (no @) in
mode delphi are open as well.

2026-12-30: only a call of an ordinary routine refuses it (`Apply(@G)`: no
overload). `v := @G`, a field, a property, a record field, a method's or a
constructor's parameter all compile, and the call then passes the frame as the
first argument: wrong values or a crash. The same holds for `@G` into a type
`of object`, and for `@c.Method` into a plain procedural type, both of which
fpc refuses. fpc calls the code without the frame when the frame is nil; here
the type's signature needs a mark first, since a call cannot tell `is nested`
from `of object`, where a nil Self has to be passed.
