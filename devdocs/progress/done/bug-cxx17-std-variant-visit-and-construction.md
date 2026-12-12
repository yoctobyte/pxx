---
title: "C++17: std::variant construction, destruction and std::visit"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12 (partly; see below). Six gaps, all in templates. (1) CxiChain: a `...` met while an outer expansion is expanded is a whole expansion of its own (visit's `static_cast<_Vp>(__variants)...` with `_Vp = decltype(__as(declval<_Variants>()...))`, node kind 67). (2) CxtSpecAtLeast0: a synthesized value-pack element is a value, not a type (the two __gen_vtable_impl partial specializations were ambiguous). (3) CxtDeduce: explicit arguments that fill a leading pack fix only the slots before it (`__variant_cast<_Types...>(*this)` never deduced _Tp). (4) CxsDecltypeIn: decltype of a local `auto` not yet deduced is left for the analysis (is_invocable_v<decltype (l), int &> was false in every template body). (5) CxiCloneDecl keeps a template parameter's depth and index (a generic lambda in a template body could not be called: could not deduce auto:1). (6) CxeName: a parameter of an integral_constant-like class folds to its `value` (`constexpr size_t __j = __rhs_index;`). Test test/cpp17/variant_visit_and_template_deduction_gaps.cpp."
---

# std::variant construction and std::visit

Reported by pxx (12-12 list, item 4): construction failed at variant:491
(`__variant_cast`: no viable function) and visit at variant:1941 (a pack
expansion inside a decltype call, node kind 67). Behind those were the six
template gaps in the summary, each reduced and fixed on its own.

## Still open

Copy-assigning a `variant<int, std::string>` still fails. Its visitor
lambda does `constexpr size_t __j = __rhs_index; using _Tj = typename
_Nth_type<__j, _Types...>::type;`, and a template argument written
`decltype(idx)::value` is folded once for every instantiation:

```cpp
template <typename I> int fr (I idx)
{ return sizeof (typename T2<decltype (idx)::value>::type); }   // 4 4, g++ 4 8
```

`T2<I::value>` is right. Ticket:
bug-cxx17-decltype-of-a-parameter-in-a-value-template-argument-folds-once.
