---
summary: "an undeclared name behind a cast or `&` in a file-scope initialiser stored 0"
type: bug
prio: 60
track: C
---

# an undeclared name behind a cast or `&` in a file-scope initialiser stored 0

**Status: fixed 2026-12-24 (dupwt).** `long g = (long)&N;`, `{ (long)&N, 1 }` and `void (*g)(void) = N;` compiled
without a message. The finished declaration is scanned once (CCheckInitNames).
An unknown member in a designator (`.zz = 1`) was accepted too and is refused.
Reported by the seven session, run 28.
