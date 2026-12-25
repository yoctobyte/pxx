---
summary: "Stream.WriteBuffer('hello', 5) was refused"
type: bug
prio: 55
track: P
---

# Stream.WriteBuffer('hello', 5) was refused

**Status: fixed 2026-12-25 (dupwt).** The argument is the address of the first character; a string constant works as well.
