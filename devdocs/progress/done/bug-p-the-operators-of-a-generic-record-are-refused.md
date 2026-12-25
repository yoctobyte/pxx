---
summary: "class operator TS.Initialize(var a: TS) of a generic record: not a supported operand type"
type: bug
prio: 50
track: P
---

# The operators of a generic record were refused

**Status: fixed 2026-12-25 (dupwt).** The body of `class operator TStk.+` names
the template, which is no operand type. It is now buffered like every other
body of a template, and each specialization gets its own (ParseOperatorDef).

Open, and not about generics: fpc runs Initialize and Finalize on the temporary
that holds an operator's result (`x := x + y`), pxx does not.
