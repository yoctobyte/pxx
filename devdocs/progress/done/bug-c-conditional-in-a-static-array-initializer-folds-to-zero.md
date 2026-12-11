---
slug: bug-c-conditional-in-a-static-array-initializer-folds-to-zero
title: "?: / comparisons / && || ! in a static array initializer discard the whole list"
track: C
prio: 90
type: bug
status: done
created: 2026-12-11
found-by: claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11. CBraceFlatIntInitCountAt's token allowlist (the gate to the flat-integer array-init path) had no tkQuestion, tkColon, tkEq, tkNeq, tkLt/Le/Gt/Ge, tkAnd, tkOr or tkLogNot, so any element using them sent the list to the fallback that sizes it as one element and keeps no values. CEvalConstExpr already folds all of them; only the scan had to admit them. Found through pxx-built gcc cc1: gimple.cc builds gimple_rhs_class_table from DEFTREECODE as nested ?: casts, so the table read all 0, every tree code was GIMPLE_INVALID_RHS and cc1 ICEd in gimplify on every input. Integer lists only: the float path (allowFloat) folds non-literal elements with the integer folder, which hangs on a float operand (`double d[] = {1 ? 2.5 : 3.5}`, found by pxx2), so float lists keep their old path (still 0, as before). Test test/c_conditional_in_a_static_array_initializer.c (lengths first), output diffed against gcc: same."
---

Same mechanism, same shape as
bug-c-offsetof-in-a-static-array-initializer-folds-to-zero-silently: a missing
token in the allowlist, not a missing fold. Repro: `int a[] = {1 ? 4 : 5};`
gave a 1-element array holding 0.
