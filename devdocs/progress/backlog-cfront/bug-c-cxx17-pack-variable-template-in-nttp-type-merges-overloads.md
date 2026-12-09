---
title: "C++17: two function templates differing only in an NTTP type with a variable template over a pack collapse into one"
status: backlog
owner: unassigned
area: cxx17-frontend
---

# C++17: `enable_if_t<all<is_integral<U>>, bool> = true` overloads

```cpp
template <class... B> constexpr bool all = (B::value && ...);
template <class U, std::enable_if_t<all<std::is_integral<U>>, bool> = true> int f(U) { return 1; }
template <class U, std::enable_if_t<all<std::is_floating_point<U>>, bool> = true> int f(U) { return 2; }
int main() { return f(1); }   // g++: 1; pxx: "no viable function for a call to f"
```

Only one `f` reaches overload resolution: the second declaration is taken
for a redeclaration of the first somewhere other than `CpSameRedeclType`
(no comparison is made). With a non-pack variable template (`isi<U>`), or
the same condition through an alias template's pack (`Req<C...>`), both
survive and resolution is right. The failure is loud (no viable
function), not a miscompile. libstdc++ writes its constraints through the
`_Requires<...>` alias, which works.
