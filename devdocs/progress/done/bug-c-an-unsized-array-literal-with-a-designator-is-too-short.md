---
summary: "`(int[]){ [3] = 4, 5 }` had two elements and wrote behind them"
type: bug
prio: 60
track: C
---

# `(int[]){ [3] = 4, 5 }` had two elements and wrote behind them

**Status: done 2026-12-29 (dupwt).** The length counted the entries instead of the highest index. `sizeof (int[]){ .. }` without outer parentheses is read as well.
