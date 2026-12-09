---
title: "C++17: W<decltype(f)>::value with a local f"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: decltype of a local as a template argument

Reported by pxx2: the std::function probe needs it, through the
decltype of a lambda.

`S f{1}; W<decltype(f)>::value` (and through `using L2 = decltype(f)`) was
"a dependent name outside a template instantiation". The parser counts a
decltype argument as dependent, so the qualifier is the dependent
`W<decltype(f)>`. Sema resolves the specialization's arguments before
looking into it, but did so only for `typename Q::name` arguments. A
decltype argument (`ctkDecltype`) is now resolved too, after which
`W<S>` is a class and `value` is found.

Test: cases added to `test/cpp17/gcc_parse_quirks2.cpp` (a struct
local, a typedef of its decltype, and a lambda's type through
`sizeof(T)`).
