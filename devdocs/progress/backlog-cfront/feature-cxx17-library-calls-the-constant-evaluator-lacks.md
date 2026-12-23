---
title: "C++17: library calls the constant evaluator does not fold yet"
status: open
priority: 40
area: cxx17-frontend
created: 2026-12-23
---

g++ accepts these as template arguments; pxx reports "not a constant pxx can
evaluate" (an error, no wrong value):

- `constexpr std::optional<int> o = 5;`, then `o.has_value ()` and `*o`: "a
  member of an object that is not a constant";
- a constexpr function that assigns to a local `std::optional<int>`:
  "_Optional_payload is not a constexpr constructor";
- `std::variant`'s index and get: "_Move_assign_base is not a constexpr
  constructor";
- `for (auto i = std::rbegin (a); i != std::rend (a); ++i)`: "a class value".

A value that differs from g++: `std::__is_constant_evaluated ()` is false in
constant evaluation, because `__has_builtin (__builtin_is_constant_evaluated)`
answers no and libstdc++ then returns plain `false`. The library's other
branch gives the same results. Belongs with
feature-cpp17-libstdcxx-15-header-census.

Folded today: std::array, tuple's get, pair, min/max/clamp, initializer_list,
size/begin/end, string_view, `*std::rbegin (a)`, `std::optional<int> (5).value ()`.

## Done 2026-12-23

- A parenthesized, binary, unary, member or conditional argument is analysed
  before it is folded, as a bare call was (string_view's find, ==, compare).
- `S () = default;` in constant evaluation made the compiler recurse until it
  crashed. Each base and member is now default constructed.
- memchr and memcmp are evaluated; a reference to an element of a constant
  array is a place.
- `sv == "abc"` as an argument folded to 0. `__int_traits<int>::__min` names
  `__max`, whose type is the class's parameter until substituted, so the
  comparison did not fold while the instance was made, and 0 was used.
- An argument that folds only after the instance was made without it is an
  error now ("was not known where it was needed"), not 0.

Rows: string_view_calls_in_constant_evaluation,
defaulted_constructors_in_constant_evaluation.
