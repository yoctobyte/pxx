---
summary: "Val(s, r.D, c) stored integer bits, silently"
type: bug
prio: 90
track: P
---

# Val(s, r.D, c) stored integer bits, silently

**Status: fixed 2026-12-25 (dupwt).** The kind was read off the root variable, not the destination. ReadLn(f, x)
into a Single goes through a Double as well.
