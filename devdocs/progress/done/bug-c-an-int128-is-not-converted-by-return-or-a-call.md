---
summary: "`return (unsigned __int128)a * b >> 64;` from a 64-bit function did not compile"
type: bug
prio: 60
track: C
---

# `return (unsigned __int128)a * b >> 64;` from a 64-bit function did not compile

**Status: done 2026-12-29 (dupwt).** Only an explicit cast or an assignment converted. CConvertAsIfAssigned does it now, for return, arguments and assignments, to and from narrow integers, _Bool and floating types.
