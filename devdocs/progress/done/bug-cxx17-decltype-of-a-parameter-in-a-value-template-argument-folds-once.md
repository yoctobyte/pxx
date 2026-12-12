---
title: "C++17: decltype(param)::value as a template argument folds once for every instantiation"
status: done
owner: claude-pxx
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

## Fixed (2026-12-12): the decltype form

It was not folding at all: `decltype (idx)::value` was parsed as a type
argument (CpStartsType says yes for decltype, and a dependent qualifier
makes CtTyDependent without `typename`), so no value was ever computed
and every instance was T2's primary. Writing `T2<(decltype (idx)::value)>`
gave the right answer. In plain code `decltype (m)::value_type` is a type
with no typename, so the parse stays; CxtSubstArgs now asks the instance
instead: a ctkDependent over a decltype whose member is a static data
member or an enumerator becomes a value argument, folded under the
arguments (a probe: its substitution failure is restored, not reported).
Function templates, member templates, enumerators and generic lambdas,
in and out of a template. Row
cpp17/decltype_member_template_arg_type_or_value (both directions).

Not fixed here, split into
bug-cxx17-constexpr-local-from-integral-constant-param-in-template-arg:
`constexpr unsigned long j = idx; T2<j>` (variant's copy assignment uses
this form, so `w = v` with a std::string alternative still dies in C).

