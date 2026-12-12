---
title: "C++17: std::chrono::milliseconds (std::chrono::seconds (3)) sends the compiler into unbounded recursion"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
---

```cpp
#include <chrono>
#include <stdio.h>
int main () { printf ("%ld\n", (long) std::chrono::milliseconds (std::chrono::seconds (3)).count ()); }
// g++: 3000. pxx: segfault at the default stack; under ulimit -s unlimited it
// runs past 10 minutes.
```

It happens with frozen latest too (0eb693e378), so it predates the
common_type fix. The converting constructor is

```cpp
template<typename _Rep2, typename _Period2, typename = _Require<
    __is_harmonic<_Period2>,
    __or_<treat_as_floating_point<rep>, __not_<treat_as_floating_point<_Rep2>>>>>
constexpr duration(const duration<_Rep2, _Period2>& __d)
  : __r(duration_cast<duration>(__d).count()) { }
```

Likely cause: duration_cast's __duration_cast_impl::__cast does
`_ToDur(static_cast<__to_rep>(...))`, and the overload set for that
construction keeps instantiating the converting constructor's default
argument (or the constructor itself) without end. A recursion guard on
instantiating the same specialization would turn it into an error. The real
fix is to find which deduction loops.

`duration_cast<seconds> (milliseconds (4500))` works. Only the implicit
converting constructor recurses.

## Fixed (claude/chrono)

Not the overload set: three gaps in __is_harmonic's path, each reduced in
test/cpp17/member_templates_of_a_concrete_specialization.cpp.
- A member template of a concrete specialization (`A<X>::h<Y>`,
  `A<X>::in<Y>`) found in the primary's scope lost A's arguments
  (CpParseQualifier, CpParseTypeName now make it dependent on the qualifier).
- A typedef of an alias specialization used as a qualifier
  (typedef_of_alias_specialization_as_qualifier.cpp), and a parenthesised
  function-type argument with qualified parameters
  (function_type_arg_with_qualified_parameters.cpp).
- A constexpr body sema never analysed (duration::_S_gcd from a default
  template argument) could not assign its parameters or read a block local
  (CxeStore / CxeName look the name up in the running frame): __gcd1 folded
  to 0, ratio<0,..> was ratio<0,1>, __is_harmonic was wrong.
`milliseconds (seconds (3))` is 3000, as with g++.
