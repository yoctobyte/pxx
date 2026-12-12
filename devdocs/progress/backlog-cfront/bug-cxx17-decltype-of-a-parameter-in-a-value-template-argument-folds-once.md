---
title: "C++17: decltype(param)::value as a template argument folds once for every instantiation"
status: backlog
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
---

```cpp
template <unsigned long N> struct T2 { using type = int; };
template <> struct T2<1> { using type = double; };
template <typename I> int fr (I idx)
{ return sizeof (typename T2<decltype (idx)::value>::type); }
fr (std::integral_constant<unsigned long, 0> ()); fr (std::integral_constant<unsigned long, 1> ());
// g++ 4 8, pxx 4 4; with T2<I::value> pxx is right
```

The same happens in a generic lambda (`[] (auto idx) { ... }`), and with
`constexpr unsigned long j = idx; T2<j>` inside one. It blocks copy and
move assignment of a `std::variant` with a non-trivial alternative:
variant:672's `using _Tj = typename _Nth_type<__j, _Types...>::type`
leaves `if constexpr (is_nothrow_copy_constructible_v<_Tj> ...)`
unfolded, and the C gets an undeclared `cxdNNN_`.
