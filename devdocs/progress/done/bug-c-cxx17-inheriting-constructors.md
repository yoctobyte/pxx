---
title: "C++17: inheriting constructors (using Base::Base)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `using Base::Base;`

The parser recorded inheriting using-declarations, but sema never used
them: `D d(3)` gave "no constructor of `D` takes int". This blocked the
e2e unique_ptr case (`__uniq_ptr_data`'s `using __uniq_ptr_impl<_Tp,
_Dp>::__uniq_ptr_impl;`).

- `CxsInheritedCtors` makes, per class, one constructor
  `D(params) : Base(params) {}` for each Base constructor, rvalue
  references forwarded as xvalues. It skips copy/move, those D declares
  with the same parameters, and the default constructor unless D has no
  implicit one. These constructors stay out of D's scope, so they don't
  suppress D's implicit default constructor. `CxsCtorSet`, direct init
  and braced init (with arguments) consider them.
- A mem-initializer naming the base (`D(int, int) : B(...)`) found
  the using-declaration, which looks up as D itself, so it became a
  delegating call (or quietly `B()`). `CpMemInitBase` now picks the base
  of that name.

Test: `test/cpp17/inheriting_constructors.cpp` in the `--cxx17` row.
unique_ptr now stops at `std::get<0>` on a tuple, which is ambiguous.
That predates this fix: `std::get<1>(t)` on a plain `std::tuple` fails
the same way.
