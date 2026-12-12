---
title: "C++17: a constexpr local initialized from an integral_constant parameter, as a template argument"
status: done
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

## Fixed (2026-12-12)

Three causes, all silent wrong-instance choices:

1. CxeName's cdkParam arm (a parameter of an integral_constant-like class
   converted to its integer) took CxtClassOf of the parameter's declared
   type, a template parameter until substituted (`I idx`, `auto idx`):
   now CxtSubstType first.
2. A member function body inside a class is parsed once the class is
   complete (CpDeferBody), and CpTDepth was not restored for it: a member
   template of a plain class had its body parsed at depth 0, so
   CpArgsDependent took `I::value` for concrete and resolved
   `T2<I::value>::type` once. CpDeferTDepth now records the depth.
   (Out-of-class definitions and member templates of class templates
   were right.)
3. A generic lambda's body was parsed at the enclosing depth, not one
   deeper, the same way at namespace scope.

Row cpp17/value_args_in_member_templates_and_generic_lambdas.

Still open, filed separately: std::variant copy assignment with a
std::string alternative now stops at variant:1044 (std::__invoke in the
raw index visitor, bug-cxx17-variant-raw-index-visit-invoke), and a
generic lambda inside a member template of a plain class cannot see its
own parameter in a local alias (bug-cxx17-generic-lambda-in-member-template-param-not-declared).

