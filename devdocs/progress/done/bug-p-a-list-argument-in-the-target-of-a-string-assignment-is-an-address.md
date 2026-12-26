---
summary: "a.Id.Dep([b]).N := text passed the address of the hidden list instead of the list: a crash"
type: bug
prio: 70
track: P
---

# a.Id.Dep([b]).N := text passed the address of the hidden list instead of the list: a crash

**Status: fixed 2026-12-25 (dupwt).** InLValueWrite makes a dynamic array variable its slot while the address of a store is emitted; every back end now clears it around a call in that address.
