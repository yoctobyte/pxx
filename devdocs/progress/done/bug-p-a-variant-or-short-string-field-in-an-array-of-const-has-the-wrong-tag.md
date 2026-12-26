---
summary: "Format with a short string field printed its address; a Variant, an interface and a WideChar arrived as vtInteger"
type: bug
prio: 80
track: P
---

# Format with a short string field printed its address; a Variant, an interface and a WideChar arrived as vtInteger

**Status: fixed 2026-12-25 (dupwt).** Tags 13, 14 and 9 as in fpc; TVarRec.VVariant is typed; Format and libwriteln read them through PXXVarRecHook, which the compiler sets only where a Variant goes into such an array (else 40 KB of conversions in every program that uses Format). A short string of any kind stays vtAnsiString here (fpc: vtString), and Currency stays vtExtended.
