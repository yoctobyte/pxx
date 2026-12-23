---
title: "c_voidcond26 is red on master: sizeof(*(c ? ip : vp)) and __is_constexpr give the wrong type"
status: done
area: cfront
created: 2026-12-23
---

test/c_void_pointer_conditional_and_choose_expr_const.c (row c_voidcond26)
fails on master 3ebdef6834, with and without the ?: condition-branching change:

    expected            got
    1 1 1 4             1 1 4 4
    4 1 4               1 1 4
    1 0 3 3 7           0 0 3 3 7
    105 3               0 3

So the type of `c ? int* : void*` (void * unless the void arm is a null
pointer constant, C11 6.5.15p6) and the `__is_constexpr` idiom built on it
regressed since the row last passed. Not bisected; found while checking the
?: change (the same output before and after it).

## Fixed 2026-12-23

Cause: 56939fb579 (deref of a conditional of addresses) added an early
exit to CNodePointeeTk for C that took the then-arm always, ahead of the
C11 6.5.15p6 rule. The early exit now applies the same rule (null pointer
constant arm takes the other, else a void * arm makes void *).
c_voidcond26 matches gcc; c_deref_conditional_of_addresses still rc 42.
