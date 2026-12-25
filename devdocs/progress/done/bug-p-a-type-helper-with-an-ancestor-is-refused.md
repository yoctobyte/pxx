---
summary: "type helper(TStringHelper) for string was refused"
type: bug
prio: 45
track: P
---

# A type helper with an ancestor was refused

**Status: fixed 2026-12-25 (dupwt).** `type helper(TBase) for T` and `record helper(TBase) for T` inherit the base
helper's members, as class helpers already did.
