---
summary: "System.Output in a class with a property Output was the property"
type: bug
prio: 40
track: P
---

# System.Output in a class with a property Output was the property

**Status: fixed 2026-12-28 (dupwt).** Every site that prefers a member to a global goes through OwnFieldBeatsSym, which now sees the qualifier.
