---
title: "C++17: library calls the constant evaluator does not fold yet"
status: open
priority: 40
area: cxx17-frontend
created: 2026-12-23
---

g++ accepts these as template arguments; pxx reports "not a constant pxx can
evaluate" (an error, no wrong value):

- `for (auto i = std::rbegin (a); i != std::rend (a); ++i)`: "a cast to a
  non-integral type" (a pointer made into a reverse_iterator);
- `std::optional<int> (5).value ()`: "_Optional_base has no body" (an
  inherited or defaulted constructor);
- one of `std::string_view` find, ==, substr or compare: "an unresolved call"
  (not reduced further).

Folded today: std::array, tuple's get, pair, min/max/clamp, initializer_list,
size/begin/end.
