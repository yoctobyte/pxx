---
title: "C++17: sizeof...(P) in a deduced signature's SFINAE condition never folded"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `__enable_if_t<(__i >= sizeof...(_Types))>`

The constexpr evaluator (`CxeEval`) had no case for `cnkSizeofPack`. A
condition naming a pack's length therefore didn't fold during
deduction, so the overload was never removed:
- `std::get<0>(t)` chose tuple's deleted `__get_helper` (an exact match
  on `const tuple&`) and linked against an undefined symbol.
- tuple's constrained constructors were all viable, so `tuple<int>
  t(4)` found none and `tuple<int, int> t(1, 2)` was ambiguous.

`CxeEval` now folds `sizeof...(P)` to the number of arguments the pack
is bound to in the template context (`CxtPackLenNamed`). The e2e cases
pair_tuple, unique_ptr and sort now compile and print the same as g++.

The same batch also sets `cdfNoLookup` on the synthesized inheriting
constructors: pxx noticed that a name-index rehash would otherwise have
filed them under the class's name.

Test: `test/cpp17/sizeof_pack_sfinae_and_deref_call_stride.cpp` in the
`--cxx17` row. Its pointer-stride half checks pxx2's `IRPointerStride`
fix for `*f()` arithmetic, found on the same e2e vector case.
