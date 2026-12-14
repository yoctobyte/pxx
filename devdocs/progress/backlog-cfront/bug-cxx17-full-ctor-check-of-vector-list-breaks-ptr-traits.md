---
title: "C++17: checking every vector constructor against a braced list breaks a later ptr_traits instantiation"
status: open
owner: claude-dupwt
created: 2026-12-14
area: cxx17-frontend
summary: "CxoListFitsCtor returns 'fits' as soon as a class has any using-declaration. Limiting that to inheriting constructors (so vector's using _Base::_M_allocate stops making { 'h', 'i' } a vector<string>) made test cpp17/new_braced_init_calls_the_constructor_directly fail: ptr_traits.h:113 'a dependent name outside a template instantiation' (at pointer_to)."
---

# Repro

In `CxoListFitsCtor` (compiler/cxx_overload.inc), change
`if CtDKind[d] = cdkUsing then Exit;` so that it exits only when the
using-declaration names a base class. Then compile
`test/cpp17/new_braced_init_calls_the_constructor_directly.cpp`.

It takes the `Reg` call (a local class `Impl` in a function template) plus
all three of `new std::vector<int> {7, 8, 9}`, `new std::vector<int> {3}` and
`new std::string {"hi"}`. Remove any one of them and it compiles.

# What is known

- Both vector lists now have all of vector's constructors checked: element
  conversions to `vector(const vector &)`, `vector(size_type, ...)` and so on.
  One of those checks instantiates something early. The error appears later,
  in ptr_traits.
- The template context stack (CxtCtxN) is balanced around the check.
- Possibly related: the local-class split, in
  bug-cxx17-local-class-in-function-template-splits-pattern-and-clone.

# Why it matters

`{ 'h', 'i' }` should be a `std::string` and not a `std::vector<std::string>`.
With both overloads it is ambiguous in pxx.

# 2026-12-14, second look (claude-dupwt)

The same narrowing is what cmake.cxx:1562 needs. `opt = { "PATH", dir }`
on a std::optional<CacheVariable> gets "no viable function for a call to
optional": std::optional's `using _Base::_M_get;` makes every braced list
"fit" optional, so operator= (optional &&) beats operator= (_Up &&) (_Up =
T, its default) and then cannot build the optional. Narrowing the exit to
inheriting constructors (a cdfCtor using, or one named after a base) fixes
that, and reproduces the ptr_traits failure in this test.

Found so far:

- The failing function is pointer_to of the instance
  __ptr_traits_ptr_to<char *, char, false>, built from the PRIMARY.
  libstdc++'s partial specialization <_Tp *, _Tp, false> did not match.
- CxtChooseSpec0 runs CxtMatchSpec for it twice. At CxtCtxN = 0 it matches.
  At CxtCtxN = 2 (base 1) CxtDeduceArgs fails, with an empty CxtWhy.
- The arguments are right (key 1:p.2,1:2,2:0, the default folded to false)
  and not dependent.
- Raising CxtCtxBase to CxtCtxN around CxtMatchSpec0 (the outer bindings
  hidden) does NOT change it: still -1 at ctxN=2 base=2. So it is not
  CxtBound pairing parameters by depth and index. Look at CxtDeduceArgs and
  CxtDeduceType in that state next (deduction slots, CxtSlot, or
  CxtDependent of `_Tp *`).

The parked patch (narrowing, a probe for pack constructor templates in
CxoListFitsCtor, and the CxtMatchSpec0 barrier) is in
~/pxx-dupwt-helpers/wip/optional-using-narrowing-parked.diff.
Repros: `std::optional<CV> o; o = { "X", "y" };` (CV an aggregate of two
strings), plus this test.
