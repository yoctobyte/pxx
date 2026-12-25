---
summary: "mode delphi: WriteLn(g) printed garbage for a method pointer, n := g crashed"
type: bug
prio: 70
track: P
---

# mode delphi: WriteLn(g) printed garbage for a method pointer, n := g crashed

**Status: fixed 2026-12-25 (dupwt).** Only a plain variable of a plain function type was called, and only as an
assignment source or argument. ProcValueCalled decides it for any variable,
field or element, method pointers included; operands, Write arguments and
overload matching ask it.
