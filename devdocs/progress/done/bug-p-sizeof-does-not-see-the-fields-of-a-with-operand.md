---
summary: "with r do SizeOf(Key) was refused as an unknown type"
type: bug
prio: 45
track: P
---

# with r do SizeOf(Key) was refused as an unknown type

**Status: fixed 2026-12-25 (dupwt).** The operand of SizeOf now asks WithScopeTakesName, as every other name does.
