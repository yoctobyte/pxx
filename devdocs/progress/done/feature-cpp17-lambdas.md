---
slug: feature-cpp17-lambdas
track: C
prio: 4
type: feature
blocked-by: []
created: 2026-12-09
owner: claude-pxx2
summary: C++17 lambdas in the --cxx17 frontend (compiler/cxx_lambda.inc): captures, init-captures, this and *this, nesting, generic lambdas, conversion to a function pointer, each equal to g++
status: done
---

# C++17 lambdas

The parser makes a closure class with an inline operator(); cxx_lambda.inc
does the rest (workstream C).

- Captures by copy and by reference, explicit and by default ([=], [&]);
  init-captures (by value and by reference); a field per capture, named
  `__cap_<name>`, initialised in the enclosing context; nested lambdas
  capture through the lambda around them.
- `this` (a field `__this`) and, C++17, `*this` by copy (a field
  `__cself`; `this` in the body is its address, const unless mutable).
- Closure types are numbered per signature in their context, as Itanium
  mangles them (UlvE_, UlvE0_).
- Generic lambdas: operator() is a member template; its instances are
  analysed on use, so implicit captures are found by a syntactic pre-scan
  of the pattern's body. Mangling (UlT_E_, Da) is workstream B's.
- A capture-less non-generic lambda converts to a pointer to function: a
  conversion function on the closure, emitted with a static invoker; unary
  + reaches it as well.

Rows, each equal to g++: cpp17/lam_basics, lam_more, lam_generic,
lam_fnptr, lam_starthis.

Not done: a generic lambda's conversion to a function pointer (a
conversion template); lambdas whose closure is used through std::function
wait on <functional>'s invoke traits (workstream B) and decltype of a local
as a template argument (workstream A).
