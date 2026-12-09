---
title: "C++17: an overloaded function template called in a default template argument used the newest overload only"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: tuple's `bool _Valid = __valid_args<_UElements...>()`

tuple declares two `__valid_args`: `<_Up>` for one element, and `<_, _,
_Tail...>` for two or more. Its forwarding constructors default a
template parameter to `__valid_args<_UElements...>()`.

The constexpr evaluator folds such a call before sema sees it
(`CxeCallee`), and took the one template `CxeTemplateName` found, which
was the newest declaration. Given one explicit argument, the
two-or-more overload failed to specialize, so every single-element
tuple lost its forwarding constructors. As a result,
`std::tuple<int&&> t(5)` and `std::forward_as_tuple(a)` had no viable
constructor; the second is what the e2e map case hit at tuple:2681.

`CxeCallee` now walks the same-named templates (the shadow chain) and
takes the first that accepts that many explicit arguments
(`CxeTakesTArgs`) and specializes without a substitution failure.

Test: `test/cpp17/overloaded_template_in_default_template_arg.cpp` in
the `--cxx17` row. e2e map now stops at stl_tree.h:3084 (`forward`).
