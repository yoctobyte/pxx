---
slug: bug-c-a-conditional-or-comparison-in-a-float-constant-initializer-is-dropped
title: "?: and comparisons in a float constant initializer: wrong value, or pxx hangs"
track: C
prio: 70
type: bug
status: done
created: 2026-12-11
found-by: pxx2
owner: pxx2
blocked-by: []
summary: "FIXED 2026-12-11. The float constant folder (CEvalConstFloatExpr) had only + - * / and parentheses. At file scope `double s1 = 1 ? 2.5 : 3.5` took the condition's value (1) and skipped the rest, `double s2 = 2.5 > 1.0` was 2.5, `(int) (0 ? 1.5 : 7.5)` was 0, and in a float array the element `1 ? 2.5 : 3.5` hung pxx (the integer folder stalled on the float arm; the float-list guard in bug-c-conditional-in-a-static-array-initializer-folds-to-zero kept that list on its old path, all 0). The folder now has a comparison level and a conditional above it (a condition with no float leaf goes to the integer folder, which knows sizeof and casts); float-array elements that are more than a bare literal fold through it; the array scanner admits the operators for float lists too. Also: the scalar path stripped a leading minus and negated the WHOLE folded expression, so `-1.0 + 3.0` was -4; it now steps back onto the sign. Test test/c_float_conditional_static_init.c (rc 42, gcc too)."
---

Pascal note, cost one hang while writing it: inside a function, its bare
name is its Result, not a call. The conditional's arms must be spelled
`CEvalConstFloatExpr()` -- as the primary already writes
`CEvalConstFloatPrimary()`.
