---
title: "C++17: one function declared twice with differently spelled types became two overloads (vec::pop, std::swap); T (&)[N] did not deduce N"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: redeclarations whose return types are spelled differently

Reduced by pxx2 from the gcc 15.2 census.

- **vec::pop (34 files)**. vec.h declares `pop_ret_type pop(void);` in two
  partial specializations and defines it out of line as `typename
  vec<T, A, vl_embed>::pop_ret_type vec<T, A, vl_embed>::pop(void)`. The
  return types didn't compare equal, so the definition became a second
  `pop` and calls were ambiguous. A member function that isn't a template
  can't be overloaded on its return type, so an out-of-line definition
  now matches by parameters, cv and ref qualifiers
  (`CpSameRedeclParams`).
- **swap (25 files; every `std::swap`)**. `<type_traits>` declares
  `template<class _Tp> _Require<...> swap(_Tp&, _Tp&)` and
  `<bits/move.h>` defines it with `typename enable_if<...>::type`. That
  left two templates, and every call was ambiguous. `CxoSameTemplate`
  now treats two templates as one when only one is defined and their
  parameters agree. SFINAE overload pairs that differ only in the return
  type are both defined, so they stay apart.
- **`T (&)[N]`** didn't deduce N from the argument's bound (the array
  `std::swap`, and any `template<class T, size_t N> f(T (&)[N])`). The
  array case of `CxtDeduceType` now binds a value parameter named as the
  bound. `CxoTypeEqPos` compares such bounds as expressions.

Tests in the `--cxx17` row:
- `test/cpp17/out_of_line_member_return_spelled_differently.cpp`
- `test/cpp17/swap_redeclared_and_array_bound_deduction.cpp`
