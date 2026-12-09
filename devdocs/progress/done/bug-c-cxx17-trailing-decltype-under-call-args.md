---
title: "C++17: a trailing decltype return type substituted under the call's arguments"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `auto f(MI<I> it) -> decltype(mk(it.base()))`

Found on the libstdc++ e2e vector case: stl_iterator.h:3047,
"`__it` was not declared". That is the trailing return type of
`std::__niter_base(move_iterator<_Iterator>)`.

Two gaps in `CxtSubstType0`'s decltype case:
- **Outside a body**, deduction substitutes a function template's return
  type through `CxiDecltypeIsolated`, which cloned the expression but
  left the parameters with the pattern's dependent types. So
  `decltype(mk(it))` stayed `decltype(...)`, and `.` on the result
  failed. The function's parameter scope is now cloned under the
  arguments first.
- **Inside a body being instantiated**, every dependent decltype was
  cloned with that body's maps, even one written elsewhere: the trailing
  return type of a function called from the body, or a class's member
  alias (`__is_destructible_impl`'s `decltype(__test<_Tp>(0))`, which
  gave "`__test` was not declared" for vector and exception_std). Only a
  decltype written inside the body is treated that way now; the others
  go the isolated route under their own template's arguments.

Test: `test/cpp17/trailing_decltype_under_call_args.cpp` in the
`--cxx17` row. vector and exception_std now stop at stl_construct.h:224:
`is_trivially_destructible`, whose
`__bool_constant<__has_trivial_destructor(_Tp)>` is not folded. That
predates this fix and was handed to workstream B.
