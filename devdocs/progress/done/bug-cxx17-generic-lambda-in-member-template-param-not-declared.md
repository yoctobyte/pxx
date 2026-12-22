---
title: "C++17: a generic lambda inside a member template of a plain class: its parameter `was not declared` in a local alias"
status: done
owner: claude-pxx
area: cxx17-frontend
created: 2026-12-12
---

```cpp
template <unsigned long N> struct T2 { using type = int; };
template <> struct T2<1> { using type = double; };
using z = std::integral_constant<unsigned long, 0>; using o = std::integral_constant<unsigned long, 1>;
struct PA { template <class J> int m (J) {
  auto l = [] (auto idx) { using Tj = typename T2<decltype (idx)::value>::type; return (int) sizeof (Tj); };
  return l (z ()) * 10 + l (o ()); } };
// g++ 48; pxx: `idx` was not declared
```

The same lambda in a non-template member function, in a member template
of a class template, or at namespace scope is right. Present before the
2026-12-12 depth fixes too.

## Done (2026-12-22)

Fixed by an earlier lambda-in-template change (not bisected). Checked on
master 68409c26c0: the repro prints 48, as g++.
