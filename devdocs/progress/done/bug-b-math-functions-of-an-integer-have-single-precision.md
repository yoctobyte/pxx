---
summary: "with uses Math, Sqrt(i), Ln(i), Sin(i), Power(d, i) of an integer had seven correct digits"
type: bug
prio: 75
track: B
---

# with uses Math, Sqrt(i), Ln(i), Sin(i), Power(d, i) of an integer had seven correct digits

**Status: fixed 2026-12-24 (dupwt).** An integer argument prefers a Single parameter to a Double one (fpc's order),
and Math had a Single overload of every function. fpc has none. They only
widened, computed in Double and narrowed again, so nothing is lost.
Floor/Ceil of an integer above 2^24 were wrong for the same reason. The
published compiler still picked Double here; this came with the overload
ranking.

Test: test_math_functions_of_an_integer.
