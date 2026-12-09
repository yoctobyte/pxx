---
title: "C++17: decltype(e)::name in expressions and declarations"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: decltype(e) as a nested-name-specifier

Reported by pxx while working on std::__and_/__or_. Test:
`test/cpp17/gcc_parse_quirks.cpp` in the `--cxx17` row.

`int a = decltype(f(0))::value;` was "expected `)`" or "expected `;`" (at
`::`). `CpParseQualifier` already read `decltype(e)::`. While parsing,
the type of a call is unknown, so it returns the dependent qualifier
(-2) and keeps the decltype type. Three paths did not use it:

- **Expressions**: the primary parser took `decltype` as the start of a
  type (a functional cast). `decltype(...)::` now parses as an
  id-expression (`CpDecltypeQualAhead`).
- **Declarations**: the decl-specifier branch parsed only the decltype
  itself. `decltype(g())::T c` now goes through `CpParseTypeName`, a
  dependent member type that sema resolves.
- **Statements**: `CpStmtIsDecl` decides from the token after the name:
  an identifier, `*` or `&` declares; anything else is an expression.

Sema: a dependent qualifier outside a template whose type resolves now
(`CtNType2`, here the decltype) is looked up in that class. Before, it
was always "a dependent name outside a template instantiation".
