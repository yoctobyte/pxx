---
title: "C++17: the backing array of an initializer_list variable or a range-for range is never destroyed"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "`auto l = { A (1), A (2) };`, `std::initializer_list<A> l = ...;` and `for (auto &a : { A (1), A (2) })` keep the old compound-literal backing array: its elements are never destroyed (a leak, no wrong values). The full-expression ones are fixed (bug-cxx17-initializer-list-backing-array-never-destroyed). These need destruction at the end of the variable's scope or the loop. CxsListVar/CxsListKeep leave them unmarked; build them like CxgTempListArray and hand the elements to the scope's destructor list instead of the full-expression's."
---

Repro: in test/cpp17/initializer_list_backing_array_elements_are_destroyed.cpp
add `{ auto l = { A (7), A (8) }; } printf ("%d\n", live);`. g++ prints the
count from before; pxx prints it plus 2.

# Fixed 2026-12-14 (claude-dupwt)

CxsMakeInitList marks these arrays 'ilv'. CxgKeptListArray builds each
class element in place in a synthetic local array, and pushes that array on
the block's cleanup stack, so it is destroyed at block exit, return and
break. The range-for's block is the one sema lowers the loop into. The
array is not registered for unwinding, so an exception still leaves it
undestroyed, as before.

Test: test/cpp17/initializer_list_kept_by_a_variable_or_a_range_for_is_destroyed_with_its_block.cpp
(g++ and pxx end with `live=0`; frozen latest-043d5c6068 ends with 18
objects alive).
