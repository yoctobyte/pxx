---
slug: feature-cpp17-constructible-and-assignable-traits
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-08
owner: pxx
summary: "C++17 workstream B: __is_constructible, __is_assignable and their trivially_/nothrow_ forms (cxx_traits.inc) by overload resolution over constructors and operator=, with the implicitly declared special members modelled. Row cxx_constructible: 371 values equal g++'s."
status: done
---

# Constructible and assignable traits (cxx_traits.inc)

Parent: `feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx` (workstream B). This follows `feature-cpp17-type-trait-builtins`.

## How each trait is decided

- **`__is_constructible(T, Args...)`:**
  - **Reference:** an implicit conversion sequence from `declval<Arg>()`.
  - **Scalar:** value-initialized, or converted from one argument.
  - **Bounded array:** with no arguments, as its element.
  - **Abstract class, void, function:** no.
  - **Class:** `CxoResolve` over its constructors plus the implicitly declared ones, with explicit constructors allowed (direct initialization). The chosen one must be neither deleted nor non-public.
- **`__is_assignable(T, U)`:**
  - **Non-class:** a modifiable lvalue plus an implicit conversion.
  - **Class:** `CxoResolve` over its `operator=` functions and the implicit copy and move assignment, with `declval<T>()` as the object.

## Implicit special members

`CxrImplicit(d, k)` declares the implicit special members once per class:
- default constructor, copy and move constructor;
- copy and move assignment.

They go into a side scope that name lookup never sees, flagged `cdfImplicit`.

- **When each is declared:** under the [class.default.ctor], [class.copy.ctor] and [class.copy.assign] suppression rules. A user-declared move operation deletes the implicit copy operations. A move operation that would be defined as deleted is not declared, as the rule for defaulted moves gives.
- **When it is deleted** (from subobjects):
  - a reference or const member without an initializer makes the default constructor deleted;
  - a reference or const member makes copy and move assignment deleted;
  - a base or member whose own operation is not available deletes the operation.

## The trivially_ and nothrow_ forms

- **`trivially_`:** the chosen function is implicit or defaulted. For copy and move, the class has no virtual functions or bases, and each subobject's chosen operation is trivial. For the default constructor, `CxrTrivDefault` applies.
- **`nothrow_`:** the chosen function is `noexcept`, or implicit with every subobject's operation nothrow.

## Test

Row `cxx_constructible` declares the 21 classes and enums of `test/cpp17/cxx_constructible_oracle.cpp` without implicit members, as the parser leaves them. It evaluates 17 traits per type through `CxeEval` on `cnkTypeTrait` nodes, plus 14 one-off cases (references, arrays, void, built-in assignment). All 371 lines equal g++'s builtins, built with both fpc and pxx.

## Not yet

- Inheriting constructors (`using B::B`).
- `noexcept(expr)` specifications that are not literal (`cdfNoexcept` is taken as given).
- Aggregate parenthesized initialization (C++20).
- Default member initializers that make a default constructor not `noexcept`.
- `__is_invocable` and `__is_nothrow_convertible`.
