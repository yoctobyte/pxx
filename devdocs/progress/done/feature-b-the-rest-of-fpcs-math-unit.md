---
summary: "Math lacked InRange, EnsureRange, IfThen, SameValue, IsZero, Sum, Mean, StdDev, RandomRange, DivMod, the finance calls and more"
type: bug
prio: 50
track: B
---

# Math lacked InRange, EnsureRange, IfThen, SameValue, IsZero, Sum, Mean, StdDev, RandomRange, DivMod, the finance calls and more

**Status: fixed 2026-12-24 (dupwt).** 49 names added, for Double and Single arrays (and Integer where fpc has it),
plus Min/Max for Int64, which went through Double.

Absent: rounding and precision mode, ClearExceptions, EInvalidArgument, the
pointer-and-count forms of the statistics calls. Float is Double, so a `var`
result of type Float is an 8-byte one.

Test: test_math_statistics_ranges_finance.
