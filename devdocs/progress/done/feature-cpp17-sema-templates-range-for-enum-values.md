---
title: "C++17 sema: template instances on use, range-for, enumerator values"
status: done
owner: claude-dupwt
track: C
area: c
---

## What (2026-12-09, claude-dupwt, workstream A)

- **Function templates:** a specialization chosen by overload resolution,
  and a used member of a class instance, gets its body from
  CxtInstantiateFunc (workstream B) when the worklist reaches it.
- **Class templates:** CxsResolveT replaces every non-dependent `X<args>`
  (ctkSpecial) in a type with its CxtInstantiateClass instance. It runs on
  variable and parameter types, function types, overload candidates,
  casts, `new` and expression types. A class's fields, bases and members
  get it once, when the class is first met.
- **Array bounds:** a bound the parser left as an expression
  (`Item items[Capacity]`) is analysed in its class's scope and folded.
- **Range-for:** lowered in sema exactly as the standard spells it
  (`__range`, `__begin`, `__end`). It uses member begin/end when the class
  has both, `begin(r)`/`end(r)` otherwise, and pointer arithmetic for an
  array.

## Fixed on the way

- Enumerators always had the value 0. The parser keeps `= e` as an
  expression and nothing computed CtDIVal. CxsEnumValues fills a whole enum
  in declaration order (the initializer's value, else previous + 1) the
  first time one of its enumerators is named. cpp_modern_basics printed
  `color red 0 0` for `Color::Green = 5`, `Size::Large = 9`.
- A negative literal with a suffix was emitted as `(-1590)L`, which C
  rejects. It is now `(-1590L)`.

## Test

None of the template rows passes end to end yet; B owes mem-initializers in
instances, array bounds under substitution, the type of a non-type argument
in mangling, and non-type default template arguments. cpp_modern_basics is
down to the instantiated `Box(T v) : value(v)` (the first of those). The
existing `--cxx17` Makefile row (7 old rows equal to g++) guards the rest.
