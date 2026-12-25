---
summary: "GetPropList(obj, list) wrote through an unset pointer"
type: bug
prio: 60
track: P
---

# GetPropList(obj, list) wrote through an unset pointer

**Status: fixed 2026-12-25 (dupwt).** The two-argument forms allocate, as in FPC; ours into the caller own buffer is GetClassPropList. Lookup by name ignores case. Boolean properties have names.
