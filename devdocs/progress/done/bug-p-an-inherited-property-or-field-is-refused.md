---
summary: "inherited Items[i], inherited P := x were refused"
type: bug
prio: 50
track: P
---

# An inherited property or field was refused

**Status: fixed 2026-12-25 (dupwt).** `inherited` took methods only. It takes properties, indexed properties and
fields now, for reading and writing, with the ancestor's accessor called
statically. fpc 3.2.2 calls an overridden virtual getter again and recurses
until the stack ends; we call the ancestor's.
