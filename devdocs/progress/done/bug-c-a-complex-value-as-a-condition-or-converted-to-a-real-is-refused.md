---
summary: "`if (z)`, `!z`, `z && x` and `double d = z` were refused"
type: bug
prio: 45
track: C
---

# `if (z)`, `!z`, `z && x` and `double d = z` were refused

**Status: done 2026-12-29 (dupwt).** A condition compares both parts with 0; a conversion to a real type takes the real part.
