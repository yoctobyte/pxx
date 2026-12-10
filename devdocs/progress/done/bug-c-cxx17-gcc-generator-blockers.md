---
title: "C++17: three gcc generator-program blockers (range-for over a braced list, nested class via a derived specialization, class defined after a same-named variable)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

gcc's build-machine generators (build/gen*.o, -DGENERATOR_FILE) are not in
the host census. Compiled with pxx, 39 of 43 passed. genversion only needed
its Makefile defines; the other three hit frontend bugs:

- read-rtl.cc `for (auto attrs : { codes.attrs, ints.attrs, modes.attrs })`:
  "`begin` was not declared". CxsRangeFor now makes the braced list a
  std::initializer_list<E>, E from the first element (CxsMakeInitList).
  Test: cpp17/range_for_over_braced_list.
- genrecog.cc `state::range` with state : list_head<decision>: the primary's
  nested class stood in for the instance's. A nested class found through a
  concrete specialization base is now a deferred `via::name` type, as a
  typedef already was. Test: cpp17/nested_class_through_derived_specialization.
- genautomata.cc `struct description;`, `static struct description
  *description;`, then the definition: the definition made a second class.
  It now completes the class the variable hides. Test:
  cpp17/class_defined_after_same_named_variable.
