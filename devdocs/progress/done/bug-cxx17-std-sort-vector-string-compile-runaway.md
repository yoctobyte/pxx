---
title: "C++17: std::sort on a vector<std::string> never finishes compiling"
status: done
owner: claude-pxx
area: cxx17-templates
created: 2026-12-13
summary: "FIXED 2026-12-13 (reported by pxx2 from cmake: nine units timed out). Partial ordering's synthesized types reach allocator_traits through __alloc_rebind<__synth, __synth>, an alias that cannot resolve over them; CxtTypeKeyS keyed such an alias specialization by its handle, so each copy was a new allocator_traits instance whose members made another. Now keyed by alias + arguments."
---

Repro (pxx2): `std::vector<std::string> k{"b","a"}; std::sort(k.begin(), k.end());`
ran > 150 s and 1.25 GB, on master since at least 6446c78ba9.

A trace of CxtInstantiateClass showed tens of thousands of
`allocator_traits<__alloc_rebind<__synth165, __synth163>>` and
`is_empty<...>` instances, each keyed `class:1:<new type handle>`.

Fix: CxtTypeKeyS (cxx_template.inc) keys an alias specialization it
cannot resolve as `A<decl><args>`, so equal ones share an instance.

Test: cpp17/sort_strings_partial_ordering_alias_key (3 s; frozen: timeout).
