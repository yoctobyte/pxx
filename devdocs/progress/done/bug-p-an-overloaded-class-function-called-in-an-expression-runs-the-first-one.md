---
summary: "`x := TC.F(5)` ran the first overload of F whatever the argument"
type: bug
prio: 80
track: P
---

# `x := TC.F(5)` ran the first overload of F whatever the argument

**Status: fixed 2026-12-24 (dupwt).** Silent, and a crash when the first one takes a string. As a statement it was right.

Test: test_class_function_overload_in_an_expression.
