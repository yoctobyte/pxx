---
slug: bug-cpp17-constexpr-local-as-template-argument
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: a constexpr local of a function template used as a template argument (impl<c>::go) was "a dependent name outside a template instantiation"
status: done
---

# constexpr local as a template argument

While a body is instantiated the evaluator looks the name up in the pattern scope (CxiCurScope), so its initializer evaluates under the arguments. libstdc++ __uninitialized_default_n's __can_fill.

Row: cpp17/template_gcc_shapes.
