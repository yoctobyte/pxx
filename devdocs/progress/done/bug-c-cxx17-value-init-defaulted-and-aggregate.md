---
title: "C++17: value-initialization of a defaulted-constructor class or an aggregate with constructed members"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

`T ()` / `T {}` value-initialize: a class whose default constructor is not
user-provided is zeroed first, then its implicit constructor runs
([dcl.init]/8). pxx called the defaulted constructor of `vec () = default`
without zeroing (genautomata `vla_hwint_t transition_vect = vla_hwint_t ();`
segfaulted in truncate; genmatch vec::copy `vec new_vec{ };` returned junk).
For an aggregate whose member has a constructor, `T ()` ran the members'
constructors without zeroing, and `T x{}` zeroed without running them.

CxgConstructInto zeroes before a defaulted default constructor and before
the implicit default init. CxsInit makes an empty braced list of such a
class a no-argument construct. Found with pxx2 (repro) while
checking gcc's generator programs; pxx2 fixed the placement-new case.
Test: cpp17/value_init_defaulted_and_aggregate.
