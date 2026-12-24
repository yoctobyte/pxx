---
summary: "A list or string list read nil or an empty string beyond its end"
type: bug
prio: 50
track: P
---

# A list or string list read nil or an empty string beyond its end

**Status: fixed 2026-12-24 (dupwt).** fpc raises EListError and EStringListError; so do Items, Delete, Insert, Objects and Strings now. A write to a sorted list is refused as in fpc.
