---
summary: "Bare names did not reach helper members, class constants under with, or an ancestor helper"
type: bug
prio: 50
track: P
---

# Helper members and class constants by bare name

**Status: fixed 2026-12-25 (dupwt).** As fpc: a class's method names the members of its helper bare (a record's does
not), a helper names the constants and class vars of its class, `inherited M`
in a helper reaches the ancestor helper and then the class, `class helper(TH)`
keeps its ancestor (it was dropped), `with c do K` finds a class constant, and
a routine's own constant wins over the class's.
