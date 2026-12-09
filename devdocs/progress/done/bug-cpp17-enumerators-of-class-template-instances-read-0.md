---
slug: bug-cpp17-enumerators-of-class-template-instances-read-0
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: an unscoped enumerator of a class template instance (template<class T> struct w { enum { width = sizeof(T) * 8 }; }) read 0, so libstdc++'s __is_integer_nonstrict<_Tp>::__width made __numeric_traits_integer::__digits 0 and std::__bit_width(5ul) wrong (frank-user). The evaluator now values enumerators on demand: an instance's from the pattern's initializer under its arguments, with untyped nodes typed by C's rules and sizeof/cast types substituted, and a dependent using-declaration (using Base<T>::__value) followed to the instance base's member. Rows cxx_constexpr and cxx_instantiate cover it; w<long>::width, w<char>::width, tr<long>::dg print 64 8 63 as g++."
status: done
---

# Enumerators of class template instances read 0

frank-user's repro:

    template <class T> struct w { enum { width = sizeof(T) * 8 }; };
    template <class T> struct tr { static const int dg = w<T>::width - 1; };

printf of `w<long>::width`, `w<char>::width` and `tr<long>::dg` gave `0 0 -1`; g++ gives `64 8 63`. In libstdc++, `__is_integer_nonstrict<_Tp>::__width` (`__value ? sizeof(_Tp) * __CHAR_BIT__ : 0`, with `using std::__is_integer<_Tp>::__value;`) feeds `__numeric_traits_integer::__digits`, and through it `std::__bit_width`.

Four gaps:
- `CxtCloneMembers` copied an unscoped enumerator without its enum (`CtDTarget`) or value.
- The parser instantiates `w<long>` before sema installs the evaluator hook, so a value cannot be folded when the class is instantiated.
- Sema never analyses a pattern's initializer, so its nodes have no types, and `CxeBinary` refused `sizeof(T) * 8` as "a non-integral *".
- A cloned using-declaration lost its target.

## Fix

- `CxtCloneMembers`:
  - an instance's enumerator gets the instance's enum (`CtDTarget`, type) and no body, so sema does not analyse the pattern's initializer in the instance;
  - an enum keeps its underlying type;
  - a using-declaration keeps its target, and a dependent one (`using Base<T>::name`) is resolved in the instance's base.
- `CxeEnumerator` (cxx_constexpr) values any enumerator on demand, memoized. The value is its initializer: for an instance, the pattern's, evaluated under `CxtPushEnclosing` with unqualified names looked up from the pattern's class (`CxeScope`). Without an initializer it is the previous enumerator of the same enum plus 1, or 0 for the first. An enumerator not tied to an enum keeps sema's `CtDIVal`.
- `CxeName` follows using-declarations to their target, resolving a dependent one under the current arguments.
- `CxeTypeOf` supplies types for untyped nodes: comparisons and logical operators give bool, sizeof unsigned long, and arithmetic the usual conversions. Casts and sizeof substitute their type under the current arguments (`(_Tp)(-1)`, `sizeof(_Tp)`), and a functional cast `T(x)` reads its kid.
- `CxtSubstType` maps an enum type nested in a pattern to the instance's (`CxtNestedInstance`).

## Test

- Row `cxx_constexpr`, against g++:
  - `Wn<5>::width + 100 * Wn<5>::next` = 1110;
  - `Dv<int>::width` through `using Bv<T>::value` = 4;
  - `Ws<long>::width + 1000 * Ws<unsigned>::sgn + 10000 * Ws<short>::sgn` = 10064, with the initializers left untyped as sema leaves them.
- Row `cxx_instantiate`: `w<64>`'s enumerators belong to its own enum and have no body.
- End to end: frank-user's repro prints `64 8 63`, and `std::__bit_width((unsigned long)5) - 3` exits 0.
