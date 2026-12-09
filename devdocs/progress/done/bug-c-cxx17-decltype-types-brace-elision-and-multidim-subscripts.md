---
title: "C++17: decltype types emitted as int, brace elision, multi-dimensional subscripts, __func__"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: decltype types, brace elision, multi-dimensional subscripts, `__func__`

Found by the tools/cxx/e2e census (array, exception_std) and by the test
written for them. Test: `test/cpp17/decltype_braces.cpp` in the `--cxx17`
row (compared with g++).

## Wrong code (silent)

- **`decltype(e)` was never resolved.** The type stayed `ctkDecltype` and the
  C emitter printed it as `int /* decltype(...) */`. So `decltype((a)) r = a`
  made a copy, not a reference, and `decltype(f())` of a `long` was 4 bytes.
  `CxsDecltypeOf` now applies [dcl.type.decltype] (the declared type for an
  unparenthesized name or member, otherwise T& for an lvalue and T&& for an
  xvalue), and `CxsResolveT` calls it for every type that no longer depends
  on a template parameter. `sizeof(type)` now resolves its operand.
- **`m[1][0]` on `int m[2][2]` crashed.** The emitter printed the array decay
  as `((int (*)[2])(m))[1]`, and pxx's C frontend loses the row shape of a
  subscripted pointer-to-array *expression* when the result decays again
  (`(int *)(((int (*)[2])m)[1])` faults in plain C too; that frontend bug is
  still open). A subscript of an implicitly decayed array now subscripts
  the array itself.
- **A char array member from a string literal** (`struct N { char b[4]; };
  N n = {"x", "yz"}`) was emitted as `((char [4])("yz"))`, which is garbage
  in C. The literal now initializes the member directly.

## Refused before

- Brace elision ([dcl.init.aggr]): `std::array<int, 4> a = {1, 2, 3, 4}`
  failed with "too many initializers", and so did `Q q = {4, 5, 6}` for a
  member aggregate and `P arr[2] = {1, 2, 3, 4}`. `CxsElide` regroups the
  scalars to fill each sub-aggregate. Nested lists are emitted as plain
  braces (`CxgInitBraces`), not compound literals.
- `__func__`, `__FUNCTION__`, `__PRETTY_FUNCTION__` were "not declared". They
  are now the enclosing function's name. g++'s pretty form spells the full
  signature; the name is enough for the assertion messages that use it.
- A `decltype` base (`struct D : decltype(make_base())`) and a lookup into
  a class whose bases were not prepared yet: bases resolve in the class's
  enclosing scope, and a qualified lookup into a class prepares it first.

The `__and_<...>::value` census failure still needs pxx (workstream B): a
dependent decltype base in a class template, plus the `__and_fn(int)` /
`__and_fn(...)` overload with alias-pack SFINAE.

Also: `test/cpp17/parse_cases.expected` updated for 627e34d1ba (out-of-line
definitions merge into their declarations). Master's own output had changed.
