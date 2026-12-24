---
summary: "`out Obj` of an interface method accepted only a Pointer"
type: bug
prio: 60
track: P
---

# `out Obj` of an interface method accepted only a Pointer

**Status: fixed 2026-12-25 (dupwt).** The interface method path parsed an untyped parameter
but did not record it as untyped, so `u.QueryInterface(IID, i)` had no matching overload. S_OK, S_FALSE, E_NOINTERFACE,
E_UNEXPECTED and E_NOTIMPL are also known without `uses`, as in fpc.
