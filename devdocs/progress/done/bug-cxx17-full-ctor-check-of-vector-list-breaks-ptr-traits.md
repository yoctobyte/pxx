---
title: "C++17: checking every vector constructor against a braced list breaks a later ptr_traits instantiation"
status: done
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

# Fixed 2026-12-14 (claude-dupwt)

The cause was a read through a freed array, not the template contexts. In
CxtDeduceArgs, `CtAVal[CxtFoldArg(pa)] <> CtAVal[CxtFoldArg(aa)]` reads the
left element through CtAVal, and the right CxtFoldArg can make an argument.
When CtArg grows CtAVal, the left side reads the old, freed array. Both FPC
and pascal26 load the array before the second call (a standalone Pascal
check crashes under FPC with runtime error 216). So the `false` of
__ptr_traits_ptr_to<_Tp *, _Tp, false> compared garbage, depending on how
many arguments the unit had made so far. That is why it showed only in some
units, and why the ctxN=2 traces were a red herring. Each side is now folded
into a local first. No other line has the two-call pattern (checked by
grep).

With that fixed, the narrowing landed with it:

- CxoListFitsCtor leaves out a using-declaration that is not an inheriting
  constructor (CxoUsingIsInheritedCtor: cdfCtor, or named after a base).
- It probes constructor templates with a parameter pack instead of
  accepting them unchecked.

Together these fix `opt = { "PATH", dir }` (cmake.cxx:1562).

Tests:

- test/cpp17/optional_assigned_from_a_braced_list_builds_the_value.cpp
  (g++ `5 X y`);
- test/cpp17/new_braced_init_calls_the_constructor_directly.cpp, which the
  narrowing alone broke, passes again.
