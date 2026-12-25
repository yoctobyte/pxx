---
summary: "property P: TPoint write SetLocation called SetLocation(X, Y)"
type: bug
prio: 60
track: P
---

# A property with an overloaded accessor called the first one

**Status: fixed 2026-12-25 (dupwt).** The accessor was looked up by name only. FindPropMeth picks the overload with
the property's index parameters and type.

Also fixed: `with c do P := x` stored into the field P reads instead of
calling P's setter (bug-p-with-scoped-property-write-skips-the-setter).
