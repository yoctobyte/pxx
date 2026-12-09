---
title: "C++17: overloaded operator-> was not implemented"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `x->m` on a class object

`->` accepted only pointers, so any `operator->` gave "`->` on a
non-pointer", even for a non-template class. It blocked the e2e
unique_ptr case, and list_deque at stl_list.h:1106 (`__guard->_M_valptr()`
on `__allocated_obj`).

`CxsMember` now rewrites `x->m` on a class as `(x.operator->())->m`,
resolved like any member call, and applies it again while the result is
still a class ([over.ref]).

Test: `test/cpp17/overloaded_arrow_operator.cpp` in the `--cxx17` row.
It covers a plain class, a class template with a base, a chained
operator-> and use inside an instantiated body.
