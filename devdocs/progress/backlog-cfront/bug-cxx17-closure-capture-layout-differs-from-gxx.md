---
title: "C++17: a closure capturing this and two ints is 24 bytes, g++'s 16 (capture order or packing differs: ABI)"
status: backlog
owner: claude-pxx
area: cxx17-abi
created: 2026-12-12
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
