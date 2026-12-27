---
summary: "with r do OnNull := @NullV took the protected NullV of r in another unit, not the method of Self"
type: bug
prio: 65
track: P
---

# with r do OnNull := @NullV took the protected NullV of r in another unit, not the method of Self

**Status: fixed 2026-12-25 (dupwt).** The scopes of a with skip members this place may not see.
