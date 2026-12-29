---
summary: "C++: `s << next() << next()`, `a.f(x()).g(y())` and `T{next(), next()}` evaluated the right operand first"
type: bug
prio: 70
track: C
---

# C++: `s << next() << next()`, `a.f(x()).g(y())` and `T{next(), next()}` evaluated the right operand first

**Status: done 2026-12-29 (dupwt).** C++17 fixes the order of <<, >>, [], ., (), =, op= and of a braced list. The C stage evaluates arguments right to left, so the emitter puts the operand that comes first in a temporary where the order can be seen (CxgArgsLtr, CxgFirstMatters, CxgOrdMatters).
