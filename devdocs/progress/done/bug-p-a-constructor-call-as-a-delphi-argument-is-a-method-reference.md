---
summary: "mode delphi: Take(TFoo.Create) passed a method pointer"
type: bug
prio: 90
track: P
---

# mode delphi: Take(TFoo.Create) passed a method pointer

**Status: fixed 2026-12-25 (dupwt).** 712fdb1e28 (2026-12-24) made `obj.Meth` in argument position a reference
when the method cannot be a value; a constructor was taken for one.
