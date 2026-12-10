---
title: "C++17: a class declared later hid a same-named variable in expressions"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `builtin_info[k]` after `struct builtin_info` exists

gcc tree-core.h declares the array `builtin_info`. tree-loop-distribution.cc
later declares `struct builtin_info`. Sema runs after the whole unit is
parsed, so lookup from tree.h's inline `builtin_decl_implicit` found the
newer struct and failed with "`builtin_info` is not a value" (tree.h:6176).

In C++ a variable, function or function template hides a class or enum of
the same name in the same scope ([basic.scope.hiding]). `CxsLookupFrom`
now prefers that declaration. `struct X` keeps reaching the class through
the tag lookup, including the `struct stat` / `stat ()` idiom.

Test: `test/cpp17/variable_hides_same_named_class.cpp` in the `--cxx17`
row.
