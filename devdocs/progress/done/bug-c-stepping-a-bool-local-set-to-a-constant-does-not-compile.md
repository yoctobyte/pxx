---
summary: "`_Bool b = 1; b++;` did not compile"
type: bug
prio: 50
track: C
---

# `_Bool b = 1; b++;` did not compile

**Status: done 2026-12-29 (dupwt).** The step uses the variable node twice, as target and as operand, and the constant fold replaced both. A shared target is left alone. Since c5a1d771a4; Track T run 61.
