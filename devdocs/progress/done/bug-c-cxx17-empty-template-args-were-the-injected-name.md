---
title: "C++17: X<> interned as the injected name X (std::tuple<> never a class); a literal list element makes a declarator's parentheses an initializer"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `X<>` against `X`; `sp<int> s (tag<char> (), 5)`

1. `CtTIntern` keyed a list by its contents, so no list (-1, the injected
   class name inside a template, X<its own parameters>) and an empty list
   (`X<>`) gave the same key. Once a primary template names itself in its
   body (std::tuple does, often), `std::tuple<>` was that dependent injected
   type and never resolved to a class. `t.swap (t)` was "member access on a
   non-class", and `std::forward<std::tuple<> &> (t)` was "no viable
   function". std::map's `operator[]` emplaces with `tuple<>`, so e2e map
   failed at stl_tree.h:3084 (found by pxx2). A present list now marks its
   key. e2e map moves on to tuple:2874 (the piecewise `pair` constructor).

2. `sp<int> s (tag<char> (), 5);` was taken as a function declaration
   ("expected a parameter type (at `5`)", pxx2's shared_ptr reduction).
   `CpParenStartsParams` now also scans the list's top-level elements: one
   that starts with a literal is no parameter. Template argument lists
   (a `<` right after a name) are skipped, because
   `const X<V, false> &` is a parameter.

Test: `test/cpp17/empty_template_args_and_literal_initializer.cpp` in the
`--cxx17` row.
