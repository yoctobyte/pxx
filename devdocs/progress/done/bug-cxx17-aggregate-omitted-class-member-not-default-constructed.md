---
title: "C++17: a class member a braced list leaves out is zeroed, not default-constructed"
status: done
owner: claude-pxx
area: cxx17-frontend
created: 2026-12-13
summary: "FIXED 2026-12-13: `struct T { int a; P p; }; T t{1};` left p zeroed (P's default constructor never ran) unless a later member had a default member initializer. CxsInitListTo now appends omitted members up to the last that has a default member initializer or is a class with something to construct (CxgNeedsCtor)."
---

```cpp
struct P { long c; P () : c (77) {} };
struct T { int a; P p; };
T t{1};   // g++: t.p.c == 77; pxx: 0
```

Found while checking cbc565861c (aggregate members built in place) for
regressions; not caused by it: the list has no constructed element, so it
took the old C compound-literal path, where an omitted member is zero.

Fixed in CxsInitListTo (cxx_sema.inc): the omitted members are appended
(each value-initialized through an empty list, so a class runs its default
constructor) up to the last that has a default member initializer or whose
class needs construction. Also nested (`O o{3}` with `In in` holding a P)
and at namespace scope.

Test: cpp17/aggregate_omitted_member_default_constructed.
