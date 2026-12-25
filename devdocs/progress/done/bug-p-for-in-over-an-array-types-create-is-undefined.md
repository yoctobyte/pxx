---
summary: "for s in TArray<string>.Create(...) was an undefined variable"
type: bug
prio: 50
track: P
---

# for s in TArray<string>.Create(...) was an undefined variable

**Status: fixed 2026-12-25 (dupwt).** The container starts with a type name and a dot; it is parsed as an expression.
Left: `for s in TArr(F)`, a cast of a function result.
