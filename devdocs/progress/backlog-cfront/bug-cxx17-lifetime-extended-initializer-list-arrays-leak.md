---
title: "C++17: the backing array of an initializer_list variable or a range-for range is never destroyed"
status: open
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "`auto l = { A (1), A (2) };`, `std::initializer_list<A> l = ...;` and `for (auto &a : { A (1), A (2) })` keep the old compound-literal backing array: its elements are never destroyed (a leak, no wrong values). The full-expression ones are fixed (bug-cxx17-initializer-list-backing-array-never-destroyed). These need destruction at the end of the variable's scope or the loop. CxsListVar/CxsListKeep leave them unmarked; build them like CxgTempListArray and hand the elements to the scope's destructor list instead of the full-expression's."
---

Repro: in test/cpp17/initializer_list_backing_array_elements_are_destroyed.cpp
add `{ auto l = { A (7), A (8) }; } printf ("%d\n", live);`. g++ prints the
count from before; pxx prints it plus 2.
