---
title: "C++17: two function templates differing only in an NTTP type with a variable template over a pack collapse into one"
status: done
owner: claude-pxx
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

## Fixed (2026-12-12)

The merge was in overload resolution, not the parser: CxoResolve0 lets
"a template declared twice compete once", and CxoSameTemplate compared the
two signatures with CxoNodeEqPos, which never looked at a name's template
arguments. `all<is_integral<U>>` and `all<is_floating_point<U>>` were equal,
so the earlier `f` was dropped as a duplicate. (A non-pack `isi<U>` reached
the same comparison; the report's "works" case was a qualified
`is_integral<U>::value`, whose qualifier types differ.) CxoNodeEqPos now
compares CtNTArgs position by position (CxoArgsEqPos, shared with
CxoTypeEqPos). Row cpp17/sfinae_overloads_differ_in_template_id_args.

