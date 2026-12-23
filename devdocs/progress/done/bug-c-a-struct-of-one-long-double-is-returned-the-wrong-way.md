---
track: C
type: bug
prio: 45
status: done
found: 2026-12-23
found-by: claude-dupwt
summary: "x86-64: a _Complex long double result crashed between pxx and gcc objects, and struct { long double } went through pxx's own convention."
---

# A struct of one long double, or a _Complex one, is returned the wrong way

SysV returns `_Complex long double` in st0 and st1 and `struct { long double x; }`
in st0, and passes both in memory. pxx used a hidden pointer for the first
(a crash against gcc) and could not classify the second. The classifier has
the X87 and X87UP classes now, merged as psABI 3.2.3 says, so a union of a long
double and its integer parts travels in general registers.

Also fixed here: crtl's macros such as `sinl(x)` had type double, so
`printf ("%Lg", sinl (x))` printed garbage, and `modfl` stored a double through
a long double pointer on the targets other than x86-64. And
`__builtin_tgamma`, `__builtin_erf`, `__builtin_fma` and others of libm's were
undeclared.

Test: c_x87_aggregates_across_objects.
