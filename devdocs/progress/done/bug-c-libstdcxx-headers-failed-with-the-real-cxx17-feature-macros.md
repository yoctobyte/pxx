---
title: "libstdc++ headers failed with the real C++17 feature macros"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (found 2026-12-08, claude-dupwt)

With `-include tools/cxx/gxx15-cxx17-predefs.h` (g++'s `__cpp_*` macros),
libstdc++ takes its real C++17 branches, and the C++17 parser stopped in 45 of
73 standard headers. Without the macros, 28 still failed.

## Fixed 2026-12-08 (claude-dupwt)

cxx_parse*.inc, each with a reduced case in test/cpp17/parse_cases.cpp (c23-c31):
- `nl<T>::digits < 53`: CpStartsType peeked at `<` after the qualifier,
  not after the first name, and took a comparison for a template-id.
- `friend class pd<I>;` names a specialization; it no longer declares one.
- deduction guides `template<...> X(A, B) -> X<A, B>;` (cdfGuide decls).
- `T(mk(a.b()));` is an expression statement unless the inner parentheses
  hold parameters.
- `class X<T>::sentry { ... }` and `struct outer::task<R(int)>` (qualified
  class heads; a specialization body sees the enclosing class).
- `decltype(e)::member` as a qualifier.
- `friend class std::list` finds std::__cxx11::list (qualified lookup).
- gcc complex types `__complex__ double` (a ctkTrait `_Complex`) and
  `__real__`/`__imag__`.

Also from the same session: CpTypeDependent for value args nested in type
args (ratio), static_assert's string no longer read across a CtNStr growth
(chrono segfault), catch with an abstract declarator, `__builtin_va_list`.

The Makefile row now parses 24 headers (iostream, complex, random, regex,
future, charconv, execution added) with the predefs, and shows the error
lines on failure (they go to stdout). All 73 standard headers parse.
