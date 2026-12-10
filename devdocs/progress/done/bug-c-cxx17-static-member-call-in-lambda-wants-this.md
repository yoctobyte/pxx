---
title: "C++17: a static member call in a captureless lambda demanded `this`"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `R::cmp (a, b)` in `[] (...) { ... }` inside a member function

gcc analyzer/constraint-manager.cc:613:

```cpp
m_ranges.qsort ([](const void *p1, const void *p2) -> int
  { ...; return bounded_range::cmp (br1, br2); });
```

The call path built a `this` object for any member function named without
an object whenever `this` existed. In a captureless lambda that failed
with "`this` is not captured by this lambda". The object is now taken
only when some candidate is non-static. A set of static candidates needs
none.

A stricter rule (only for non-static members of this class or a base)
broke `less_lambda.cpp` in the `--cxx17` row, which calls a member of the
enclosing class from a `[this]` lambda. So the class seen there is not
the enclosing one, which may be worth a look later.

Test: `test/cpp17/static_member_call_in_captureless_lambda.cpp` in the
`--cxx17` row.
