---
title: "C++17: out-of-line variadic member templates; const T(&)[N] bound to a T[N]"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: emplace_back out of line, and array references

- **Out-of-line variadic members** (census `vector`, "emplace_back has no
  definition"). `template<class T> template<class... A> T &V<T>::emp(A
  &&...a)` in vector.tcc never matched its in-class declaration:
  `CpSameRedeclType` had no `ctkPack` case, and two pack handles compare
  unequal. It now compares the pack's pattern, and arrays by bound and
  element.
- **`const int (&)[3]` bound to an `int[3]` lvalue** read garbage (a
  pre-existing bug, found writing the test). Sema's implicit cv-adding
  conversion is a prvalue cast, so `CxgAddr` made a temporary:
  `(t0 = (int [3])(k), &t0)`. C has no array cast. `CxgAddr` now takes
  the address of the operand.

Test: `test/cpp17/out_of_line_pack_member.cpp` in the `--cxx17` row.
`vector` now stops at vector.tcc:626, `_Guard_elts`.
