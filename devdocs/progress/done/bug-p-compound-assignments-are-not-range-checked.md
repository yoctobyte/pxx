---
summary: "Inc(r.B) and r.B += 1 wrapped silently under {$R+} for every target but a plain variable, and Inc of an enumeration ran past its last value"
type: bug
prio: 55
track: P
---

# Inc(r.B) and r.B += 1 wrapped silently under {$R+} for every target but a plain variable, and Inc of an enumeration ran past its last value

**Status: fixed 2026-12-25 (dupwt).** Under R+ or Q+ the target's parts are spilled once and the statement becomes a checked a := a op e. Left: Inc(p^) of a pointer to an enumeration, and a subrange of an enumeration.
