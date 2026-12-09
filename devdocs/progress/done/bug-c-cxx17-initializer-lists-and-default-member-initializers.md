---
title: "C++17: std::initializer_list; default member initializers in templates and aggregates"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: std::initializer_list; default member initializers

Test: `test/cpp17/initializer_lists_nsdmi.cpp` in the `--cxx17` row
(compared with g++).

## std::initializer_list (was refused)

`std::list<int> l = {1, 2, 3}` and `V v{4, 5}` were "no viable function":
a braced list never became an initializer_list. Now:

- `CxsMakeInitList` makes a braced list a `std::initializer_list<E>`
  prvalue: a backing array of the converted elements (a C compound
  literal, alive to the end of the enclosing block) and `{ pointer, count }`
  in libstdc++'s member order (_M_array, _M_len).
- [over.match.list]: a non-empty braced list tries the initializer-list
  constructor first (`CxsListCtor`), from `= {...}`, `{...}` and `T{...}`.
  `V p(4, 5)` still picks `V(int, int)`.
- A braced function argument (`sum({1, 1})`) gets an implicit conversion
  sequence ([over.ics.list], `CxoListIcs` in cxx_overload.inc). It is then
  converted by copy-list-initialization (`CxsConvertArg`).

## Default member initializers (wrong code)

- In a class template instance they never ran: `template<class T> struct A
  { T s = 5; A(int) {} };` left s as 0. The clone has no initializer of its
  own. `CxtInstantiateFunc` now instantiates a field's initializer from its
  pattern's (as it already did for static data members), and the
  constructor prologue and `CxgNeedsCtor` (the implicit constructor) ask
  for it.
- An aggregate initialized from a shorter list zero-filled the rest:
  `struct B { int s = 5; }; B c{};` gave 0. Omitted members now take their
  default member initializers, up to the last that has one.

Census after this: 16 errors, 4 same. list_deque, set and map now construct,
then stop at iterator `!=` (templates).
