---
summary: "about 75 functions of C99 <math.h> were missing"
type: feature
prio: 50
track: C
---

# about 75 functions of C99 <math.h> were missing

**Status: done 2026-12-29 (dupwt).** erf, erfc, lgamma, tgamma, fma, fdim, remquo, logb, ilogb, scalbln, nexttoward and most `f` and `l` forms. The double functions agree with glibc to 15 digits on 19 points each. fmin and fmax ignore a NaN operand now. The `l` forms compute in double.
