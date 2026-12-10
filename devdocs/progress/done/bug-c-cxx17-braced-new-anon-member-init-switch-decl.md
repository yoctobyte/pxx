---
title: "C++17: braced new of an aggregate, new T[n]{}, mem-initializer of an anonymous-union field, switch (auto x = e)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: four gcc census rows

1. `new (addr) pd_range { a, b, {} }` and `new map_value { nullptr, n, s }`
   failed with "no constructor of `pd_range` takes <none> (at `new`)". The
   braced list was handed to a constructor call. Now `CxsNew` initializes an
   aggregate (or a scalar) from the list with `CxsInitListTo`, as a
   declaration does. Fixes gcc tree-ssa-sccvn.cc and read-rtl.cc.
2. `new entry[num_ssa_names]{}` (gcc cfgexpand.cc): an empty braced list
   on an array new is value-initialization, the same as `new T[n]()`.
3. `usage_info () : flag_word (0) {}` with flag_word in an anonymous union
   (gcc gimple-ssa-backprop.cc) was "`flag_word` is not a member". The
   lookup now searches anonymous members (`CxsAnonFieldIn`). Without the
   emit side the initializer would have been dropped silently, since the
   constructor prologue walked direct fields only. `CxgCtorPrologue` now
   emits such initializers at the anonymous member's position, through its
   path (`this->__anon_7.flag_word`, `CxgAnonPath`, nested ones too).
4. `switch (auto fn = gimple_call_internal_fn (call))` (gcc
   tree-ssa-alias.cc) was "node kind 3 not supported". The condition
   declaration becomes an init-statement, and the condition is the
   variable.

All four gcc files compile.

Test: `test/cpp17/braced_new_anon_member_init_switch_decl.cpp` in the
`--cxx17` row.
