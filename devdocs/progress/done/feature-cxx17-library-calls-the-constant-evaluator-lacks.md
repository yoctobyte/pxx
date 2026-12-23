---
title: "C++17: library calls the constant evaluator does not fold yet"
status: done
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

Later the same day, the rest of the list (optional, variant, reverse
iterators):

- A constexpr object's constructor is chosen before its fields are read
  (`std::in_place`, named by an optional's initializer first).
- An inherited constructor is constexpr when the base's is; a class member
  its constructor does not name is default constructed; a defaulted copy
  reads the source; a default constructor that is a member template
  (std::variant's in C++17) is resolved as `C d {};` resolves it.
- A constexpr variable or temporary has a place while a call runs on it, one
  per variable, so `this`, `&a`, `&a.x`, std::addressof and references a
  call returns work and compare equal where they should. A returned pointer
  to such an object moves with it to the caller.
- `++i;` of a class whose operator returns *this: a dropped value may be a
  class.
- `if (T x = e)`, `while (T x = e)` and `for (; T x = e; )`.

`std::__is_constant_evaluated ()` moved to
feature-cpp17-libstdcxx-15-header-census.

Rows: constexpr_optional_variant_and_reverse_iterators,
constexpr_object_addresses_and_declared_conditions.
