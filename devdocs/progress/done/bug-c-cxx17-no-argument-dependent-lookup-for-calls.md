---
title: "C++17: unqualified calls had no argument-dependent lookup"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: ADL for `f (args)`

Only operators looked in their operands' namespaces. An unqualified call
used ordinary lookup alone, so gcc ipa-prop.cc:88's `add_vrange (vr,
hstate)` (declared only as `inchash::add_vrange`, found through
`inchash::hash`) failed with "`add_vrange` was not declared".

`CxsAdlCands` gathers the namespaces of the class and enum arguments
(through references, pointers and arrays) and joins what it finds to the
ordinary result. It does this when ordinary lookup found nothing or only
namespace-scope functions. A member, a variable or a block-scope
declaration found by ordinary lookup turns ADL off, as in the standard.
Template-ids, qualified names and operator names keep their own paths.
Not covered yet: the namespaces of a class's template arguments and
bases.

Test: `test/cpp17/argument_dependent_lookup_for_calls.cpp` in the
`--cxx17` row. It also covers ADL joined with ordinary lookup,
`swap (v1, v2)` through std::, an enum and a pointer argument.
