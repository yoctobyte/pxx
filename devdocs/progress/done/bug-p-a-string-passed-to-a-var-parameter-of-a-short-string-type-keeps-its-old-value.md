---
summary: "`FSplit(p, d, n, e)` with string variables, `var s: string[N]`: the changes were lost"
type: bug
prio: 80
track: P
---

# `FSplit(p, d, n, e)` with string variables, `var s: string[N]`: the changes were lost

**Status: fixed 2026-12-25 (dupwt).** The callee works on a temporary; its text is now stored back, in argument order.
