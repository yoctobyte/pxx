---
title: "C++17: a braced list of one object of the class did not copy or move it"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "CxoListFitsCtor checked a braced list against the declared constructors only, so { T (x) } fitted no `const T &` parameter when T has a user constructor not taking a T: the implicit copy and move constructors are not among them. `std::vector<T> v (n, { T (x) })` had no viable vector (size_type, const T &) (cmake's cmInstallCommand.cxx:493). One element of the class, or of a class derived from it, now fits ([dcl.init.list]/3.2). CxsInitListTo initializes from a single prvalue element of the class itself directly (a pass-through cast), not through a constructor overload over the elements, so a move-only class (unique_ptr member) is not copied."
---

Test: test/cpp17/braced_list_of_one_object_of_the_class_copies_or_moves_it.cpp
(g++: `3 cmp` and `101 102 1 9`). It covers the initializer_list overload
preference for { T (x) } and a move-only class.
