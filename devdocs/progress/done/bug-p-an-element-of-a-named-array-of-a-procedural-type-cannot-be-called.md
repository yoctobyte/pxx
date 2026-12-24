---
summary: "an element of a named array of a procedural type could not be called"
type: bug
prio: 55
track: P
---

# an element of a named array of a procedural type could not be called

**Status: fixed 2026-12-24 (dupwt).** `type TA = array[0..1] of TProc; var a: TA; ... a[1](7)` was refused, and so were
constant dispatch tables, array parameters, fields and results, nested arrays,
`p^(args)` and `p^[i](args)`. Only `var a: array[..] of TProc` worked.

Fixed 2026-12-24: the array type row carries the element signature
(ArrTypeElemProcSig, stored and loaded with the pointee columns);
PasNodeProcSig answers for nested indexes, dereferences and call results.

