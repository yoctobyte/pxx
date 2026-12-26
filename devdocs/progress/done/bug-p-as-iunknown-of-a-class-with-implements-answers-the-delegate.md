---
summary: "u := a as IUnknown gave the object of the property that implements another interface; u as IA then raised EInvalidCast"
type: bug
prio: 85
track: P
---

# u := a as IUnknown gave the object of the property that implements another interface; u as IA then raised EInvalidCast

**Status: fixed 2026-12-25 (dupwt).** IInterface is a parent of every COM interface, so the search for a delegating property found one. IUnknown is the object itself when it has _AddRef.
