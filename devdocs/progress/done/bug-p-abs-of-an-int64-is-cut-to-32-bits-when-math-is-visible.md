---
summary: "abs(q) of an Int64 was cut to 32 bits, silently, in a program that uses math, types, classes or contnrs"
type: bug
prio: 95
track: P
---

# abs of an Int64 is cut to 32 bits when math is visible

lib/rtl/math.pas imported math_ext.h, a leftover, and its `int abs(int)` was
taken for every argument; abs of a Double did not compile. The import is gone,
and System's Abs now stands above math's own, which serves targets without the
helpers. Found by Track T on seven, run 48.

**Status: fixed 2026-12-25 (dupwt).** test/test_abs_with_math_in_the_uses_clause.pas.
