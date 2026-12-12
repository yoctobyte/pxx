---
title: "C++17: std::variant copy/move assignment with a non-trivial alternative: no viable std::__invoke in the raw index visitor"
status: done
owner: claude-pxx
area: cxx17-frontend
created: 2026-12-12
---

```cpp
#include <variant>
#include <string>
std::variant<int, std::string> v = 5, w = std::string ("x");
w = v;   // g++ fine; pxx: variant:1044: no viable function for a call to `__invoke`
```

variant:1044 is __gen_vtable_impl::__visit_invoke's
`std::__invoke (std::forward<_Visitor> (__visitor),
__element_by_index_or_cookie<__indices> (std::forward<_Variants> (__vars))...,
integral_constant<size_t, __indices> ()...)` for __variant_idx_cookie, with
the visitor the copy-assignment's generic lambda
`[this] (auto&& __rhs_mem, auto __rhs_index) mutable`. Before
2026-12-12 this case died earlier (in C, an undeclared cxdNNN_, and the
_Nth_type<__j> folding; see done/ bug-cxx17-constexpr-local-...).

## Reduced (2026-12-12)

```cpp
#include <functional>
struct P { int k = 0;
  int a () { auto l = [this] (auto m) { k = m + 1; }; std::__invoke (l, 2); return k; } };
// g++ 3; pxx: the C has `(k = (l_m + 1))` in the operator() instance,
// "undeclared identifier 'k'" (std::invoke the same)
```

A direct call `l (2)`, or through `template <class V> void call (V &&v) { v (2); }`,
is right: `this->__this->k`. Through std::__invoke the instance's body is
first analysed in another context (likely while __invoke_result /
the deduced return type is worked out, under a probe), where the closure's
`this` is not the enclosing object's, and that analysis is the one kept.

## Fixed (2026-12-12)

Seven causes on the way, all pre-existing; row
cpp17/decltype_ref_args_and_self_qualified_templates covers each:

1. CxsFunction kept CxsUneval: a body analysed for its return type from
   inside decltype (std::__invoke_result) took the unevaluated-operand
   arm for fields, and `k` stayed a bare name in the C.
2. An explicit template argument `decltype (x) &` / `decltype (x) *`
   stayed dependent (CxsResolveArgTypes and CxsResolveT's ctkSpecial arm
   looked at a bare decltype only; CxsResolveOrDie never resolved a
   call's explicit arguments at all). CxsResolvableArg sees through
   pointers, references and arrays.
3. A function template naming itself qualified in its own body
   (`__variant::__get_n<_Np - 3>`) was not found: it joins its namespace
   only after its declaration is parsed. CpLookupIn now also looks in a
   template scope on the way out whose parent is the target scope
   (functions and templates only). std::get<3> and up failed for every
   variant.
4. CxeCall in a SFINAE probe: the analysis hook declines, and the
   unanalysed body's names (integral_constant's `return value;`) were
   looked up from the caller. Now from the callee's own scope.
5. Body cloning substituted both branches of `if constexpr`; a failure in
   the discarded one (`typename _Nth_type<npos, ...>::type`) failed the
   instance. CxiNode0 now folds the condition and clones only the branch
   kept (when it folds, and with no init-statement).
6. decltype(auto) of an xvalue deduced T, not T&&: std::__variant_cast's
   rvalue branch returned by value, and variant's move constructor
   visited and destroyed a copy (double free, rc 139).
7. (an order effect of 4: the first closure's probe resolved `value`, a
   later sibling's did not.)

std::variant<int, std::string> copy and move construction and assignment,
and std::visit, now match g++.

