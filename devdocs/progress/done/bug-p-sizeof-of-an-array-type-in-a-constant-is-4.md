---
summary: "const N = SizeOf(TArr) and array[0..SizeOf(TArr)-1] took 4, silently"
type: bug
prio: 90
track: P
---

# const N = SizeOf(TArr) and array[0..SizeOf(TArr)-1] took 4, silently

**Status: fixed 2026-12-27 (dupwt).** ParseTypeKind answers a kind of a named array type. SizeOf of an array variable is a constant too.
