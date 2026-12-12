---
title: "C++17: a constexpr local initialized from an integral_constant parameter, as a template argument"
status: backlog
owner: claude-pxx
area: cxx17-frontend
created: 2026-12-12
---

```cpp
template <class T, T v> struct ic { static constexpr T value = v; constexpr operator T() const { return v; } };
template <unsigned long N> struct T2 { static constexpr int k = 0; };
template <> struct T2<2> { static constexpr int k = 2; };
template <class I> int fn (I idx) { constexpr unsigned long j = idx; return T2<j>::k; }
auto f = [] (auto idx) { constexpr unsigned long j = idx; return T2<j>::k; };
fn (ic<unsigned long, 2> ());   // g++ 2, pxx 0
f (ic<unsigned long, 2> ());    // g++ 2, pxx: the C has `T2<cap_j>` (j taken for a capture)
```

With `std::integral_constant<unsigned long, N> idx` (N deducible) it works
(row variant_visit_and_template_deduction_gaps, from_ic). This is the form
of variant's copy and move assignment visitor (variant:662,
`constexpr size_t __j = __rhs_index; using _Tj = typename
_Nth_type<__j, _Types...>::type;`): `std::variant<int, std::string> v = 5,
w = std::string ("x"); w = v;` dies in C with an undeclared cxdNNN_.

Also seen: a generic lambda called inside a function template body,
`template <class Q> int h () { auto g = [] (auto idx) { ... }; return g (ic<unsigned long, 2> ()); }`,
gives "no viable function for a call to operator()".
