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
