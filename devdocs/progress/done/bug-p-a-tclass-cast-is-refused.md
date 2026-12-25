---
summary: "TClass(p).ClassName: undefined variable (TClass)"
type: bug
prio: 45
track: P
---

# A cast to TClass was refused

**Status: fixed 2026-12-25 (dupwt).** `TClass(p)` is a class reference: it can be assigned and compared, and has
ClassName, ClassType, InheritsFrom and the like. `TKC(p).Create.Name` works
for a `class of` type. Still refused: `c.Create` where c is a TClass.
