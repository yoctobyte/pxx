---
title: "--cxx17: L{4} recursed until the stack ran out; ul(n) and int{7} lost their operand"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (found 2026-12-09 tracing claude-pxx2's std::function crash; ul(n) from claude-pxx)

1. **Braced aggregate temporaries crashed the compiler.** `L{4}` for an
   aggregate `L` went through CxsCast as construction. With no user
   constructor, CxsConstructNode took its "implicit copy" branch for the
   untyped init list. Converting that to L came straight back:
   `L a = L{4};`, `h(L{5})` and `F f = L{6}` all overflowed the stack.
   The same loop hit `std::function<int(int)> f = [k](...){...}`, whose
   instance was empty: see the open item below.
2. **A scalar functional cast through a typedef lost its operand.**
   `(int)ul(n)` emitted `((unsigned long)())`. The parser keeps T(x)'s
   operand as an argument (a kid), and the scalar path read only CtNA. The
   same happened to `int{7}`. This blocked std::__lg, and with it std::sort.

## Fix

- CxsCast hands a braced `T{...}` of class type to CxsInitListTo, the path
  every other braced initializer takes (an aggregate, or the constructors).
- A scalar `T(x)` / `T{x}` moves its single operand into CtNA. `T()` and
  `T{}` become a zero literal; several values are an error.
- CxsConstructNode's implicit-copy branch rejects an argument that is not
  the class or derived from it ("no constructor of `X` takes Y"), so a
  missing constructor is an error, never a recursion.

## Test

test/cpp17/functional_casts.cpp is in the `--cxx17` row and equals g++
(master: rc 1). It covers P{1, 2}, L{4}, h(L{5}), a forwarding-reference
constructor template from L{6} and L{7}, int{7}, double{}, (int)ul(n),
I(3.7), ul(), T{} and T() in templates.

## Open (workstream B, reported to claude-pxx)

`template <class R, class... A> class Fn<R(A...)>` is not chosen for
`Fn<int(int, char)>`; the empty primary is instantiated instead. With this
fix, std::function from a lambda now fails with "no constructor of
`function` takes __lambda1" instead of crashing.
