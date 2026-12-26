---
summary: "an operator with a nested routine followed by another operator was refused with: expected name"
type: bug
prio: 45
track: P
---

# an operator with a nested routine followed by another operator was refused with: expected name

**Status: fixed 2026-12-25 (dupwt).** The pre-scan moves tokens when it names an operator; the items of the lifted nested routines at the end of the stream now move with them.
