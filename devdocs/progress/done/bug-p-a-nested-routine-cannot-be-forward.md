---
summary: "procedure B; forward; among nested routines was refused"
type: bug
prio: 35
track: P
---

# procedure B; forward; among nested routines was refused

**Status: fixed 2026-12-27 (dupwt).** A forward is an overload group without a first member: it gives the name, the
frame and the form of the calls, and then it goes.
