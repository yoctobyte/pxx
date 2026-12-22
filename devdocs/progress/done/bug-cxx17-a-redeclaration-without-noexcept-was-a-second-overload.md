---
title: "C++17: a function redeclared without its noexcept became a second overload"
status: done
priority: 70
area: cxx17-frontend
created: 2026-12-23
---

`extern void *malloc (size_t);` after glibc's `... __THROW` (gcc's tsystem.h)
made every malloc call ambiguous: 3 libgcov files of gcc 15. No two functions
differ in noexcept alone, so the redeclaration check ignores it
(CpLessNoexcept); the first declaration's type stays.
Row cpp17/a_redeclaration_without_noexcept_is_the_same_function.
