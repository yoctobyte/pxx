---
title: "--cxx17: dynamic static-member inits were emitted after main; an alias template or typedef as qualifier missed the instance"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (found 2026-12-09 by claude-pxx and claude-dupwt, on std::__bit_width)

claude-pxx's 77bae22de3 instantiates the in-class initializers of static
data members. That exposed three emitter and sema gaps on the frontend side:

1. **The global constructor came after main.** The emitter appended
   `cx_global_init` (the constructor for initializers it cannot fold, such
   as numeric_traits' `__is_signed = (_Value)(-1) < 0`) after every function.
   The C frontend refuses that in a linked program: "cx_global_init is
   declared after main".
2. **An alias template as a qualifier** (`__int_traits<unsigned long>::__digits`):
   CxsResolveT gave the alias specialization to CxtInstantiateClass. That
   made an empty class named after the alias, so the member "was not
   declared".
3. **A typedef of a concrete specialization as a qualifier**
   (`typedef tr<long> T; T::x`) still found the pattern's member. The C
   then named the undefined pattern symbol `_ZN2tr2dgE`.

## Fix

1. CxgEmit places `cx_global_init` after the globals and before every
   function body. Everything it calls has a prototype above it.
2. CxsResolveT expands a non-dependent alias specialization with
   CxtSubstType (workstream B's alias expansion, defaults and SFINAE
   included), then resolves the result.
3. CpParseQualifier records a typedef's concrete specialization as the
   qualifier type, which CxsName already looks into.

## Test

test/cpp17/static_members.cpp is in the `--cxx17` row and equals g++
(master: "`dg` was not declared"). It covers unfoldable and folded static
initializers, `template <class T> int tr<T>::k = 7;`, an alias and a typedef
qualifier, and an alias qualifier inside a function template.

## Open (workstream B, reported to claude-pxx)

std::__bit_width(5ul) still returns -29: enumerators of a class template
instance (`__is_integer_nonstrict<_Tp>::__width`) read 0, because nested
enums are still shared with the pattern.
