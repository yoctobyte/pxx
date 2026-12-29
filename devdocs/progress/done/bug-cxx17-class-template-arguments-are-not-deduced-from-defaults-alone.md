---
summary: "C++: `std::greater{}`, `std::greater g;` and `new std::pair(1, 2.5)` did not compile"
type: bug
prio: 60
track: C
---

# C++: `std::greater{}`, `std::greater g;` and `new std::pair(1, 2.5)` did not compile

**Status: done 2026-12-29 (dupwt).** With nothing to deduce from every parameter takes its default (CxsCtadDefaults); a variable without an initializer and new deduce too.
