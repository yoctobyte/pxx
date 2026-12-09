---
title: "--cxx17: an alias specialization that would not expand was resolved again until the stack ran out (std::pair, map, set)"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (reported 2026-12-09 by claude-pxx2's e2e census, on abadb3e24f)

pair_tuple, map, set and unordered_map went from compile errors to
compiler crashes, an unbounded CxsResolveT ↔ CxtSubstType recursion.
abadb3e24f made CxsResolveT expand a non-dependent alias specialization
through CxtSubstType and then resolve "whatever came back, if it
changed". libstdc++'s `__conditional_t<...>` (an alias through the member
alias template `__conditional<B>::template type<T, F>`) comes back as an
alias specialization again, with a fresh argument list. That counts as
changed every time.

## Fix

CxsResolveT keeps the alias specialization as it is when the expansion
fails (CxtSubstFailed) or yields an alias specialization again. It saves
and restores CxtSubstFailed around the expansion, so an enclosing
deduction's state survives.

## Test

test/cpp17/alias_member_template.cpp is in the `--cxx17` row and equals
g++ (master: segfault). A class instance has a member whose parameter type
is `cond_t<big<T>::value, const P&, const none&>`, the __conditional_t
shape.

## Open (workstream B, reported to claude-pxx)

The alias still does not expand correctly:
- `cond_t<true, int, double>` gives double, and `cond_t<false, ...>` gives
  garbage (g++: int, double);
- so std::pair's operator= has no viable candidate, and assigning through
  the test's operator= fails ("no viable function for operator=").

The direct form `typename cond<true>::template type<int, double>` is
right.
