---
title: "C++17: a template template parameter as a qualifier (and its default) was not substituted"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `Allocator <value_type>::data_alloc (n)` in gcc's hash_table

hash_table is `template<typename Descriptor, bool Lazy, template<typename
Type> class Allocator = xcallocator>`, and its alloc_entries calls
`Allocator <value_type>::data_alloc (n)`. Two gaps:

- Substituting a template-id whose template is a template template
  parameter substituted its arguments but kept the parameter. The
  qualifier stayed dependent in the instance: "a dependent name outside
  a template instantiation (at data_alloc)". `CxtSubstType0` now uses
  the template the parameter is bound to (a kind-3 argument).
- A template template parameter's default was never filled in by
  `CxtCompleteArgs`. The parser leaves the default's id-expression
  unresolved, so `CxtTTmplDefault` looks it up from the parameter's
  scope (or its qualifier).

Test: `test/cpp17/template_template_param_static_call.cpp` in the
`--cxx17` row (default and explicit argument, in-class and out-of-line).
bb-reorder.cc's next stop was hash-table.h:765.
