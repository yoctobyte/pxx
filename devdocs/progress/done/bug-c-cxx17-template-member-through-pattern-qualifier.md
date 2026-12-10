---
title: "C++17: a qualifier naming a class template pattern or its nested class kept the pattern"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

In a class template member body, `X::f` through the injected class name, or
`obj::f` naming a class nested in the template, kept the qualifying scope of
the pattern. The instance called or took the address of the pattern's member:
`_ZN4pool3obj8get_dataEPv`, `_ZN12call_summaryIPT_E14symtab_removal...`.
That left 48 undefined `base_pool_allocator::allocation_object::get_data`
references and the call_summary<T *> hooks out of the cc1 link.

CxiNode maps such a qualifier through CxtPatternInstance. It covers the
primary's pattern, a partial specialization's pattern (its pattern arguments
substituted, then the primary instantiated), and a nested class
(CxtNestedInstance). Test: cpp17/template_member_through_pattern_qualifier.
