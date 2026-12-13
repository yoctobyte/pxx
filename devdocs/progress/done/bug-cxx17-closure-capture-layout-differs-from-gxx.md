---
title: "C++17: a closure capturing this and two ints is 24 bytes, g++'s 16 (capture order or packing differs: ABI)"
status: done
owner: claude-pxx
area: cxx17-abi
created: 2026-12-12
summary: "FIXED 2026-12-13: explicit `this` is captured in its place in the capture list; under a default capture `this` is captured on first use (body order, as g++), and not at all when unused (except in a generic lambda whose prescan sees no use)."
---

```cpp
template <class V> struct Sz { static const int n = sizeof (V); };
struct W { int n = 0;
  int t3 () { int a = 1, b = 2; auto l = [this, a, b] (auto m) { return n + a + b; };
              return Sz<decltype (l)>::n; } };
// g++ 16; pxx 24
```

g++ lays the captures out in capture order: this (8), a (4), b (4) = 16.
pxx's 24 suggests a different order (a, this, b: 4 + 4 padding + 8 + 4 + 4
padding) or this placed last. A closure passed between pxx- and g++-built
objects (an inline function's lambda in a header, std::function) would
disagree on the layout. Found while reducing std::variant's visitors.

## Fixed 2026-12-13

Probing showed more than the size: [this, a, b] was 16 bytes like g++'s but
laid out a, b, this; [a, this, b] 16 (g++ 24); [=] put this first (g++: the
order the body first uses each name); [&] likewise; [=, &b] captured an
unused this (24, g++ 16).

cxx_lambda.inc:
- an explicit `this` is captured where the list names it;
- under a default capture, CxsLambda only records the type __this would
  have (CxlThisT, computed by CxlEnclosingThisT without analysing a node,
  which in a nested lambda would capture this in the enclosing closure);
  CxlOuterThisInto captures it on first use, and its initializer is
  analysed after the body with the other implicit captures';
- a generic lambda's prescan captures it at the first `this` or non-static
  member name. If the prescan sees no use, it is still captured (an
  instance needing it later would have no initializer): g++ leaves it out,
  so `[=] (auto x) { return a + x; }` keeps a this field g++ does not have.

Test: cpp17/closure_capture_layout_matches_gxx.
