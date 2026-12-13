---
title: "C++17: std::stable_sort finds no viable std::rotate (stl_algo.h:2477)"
status: done
owner: claude-pxx
area: cxx17-templates
created: 2026-12-13
summary: "FIXED 2026-12-13: two causes. std::rotate found only pstl's rotate (ExecutionPolicy&&, ...) in std, never the three-iterator one in the inline namespace std::_V2 (CxsOverloadSet now joins an inline namespace's members to the enclosing namespace's set, [namespace.def]/7); then stl_tempbuf.h's __has_trivial_constructor(_Tp) was not evaluated and mangled as `?` (the __has_trivial_* / __has_nothrow_* traits are now evaluated)."
---

Probably the overload set of std::rotate (the iterator-tag dispatch
`_GLIBCXX_BEGIN_INLINE_ABI_NAMESPACE(_V2)` rotate in std::_V2, found via
`using _V2::rotate`?) or its return type. Reduce from the four-line repro.

Tests: cpp17/inline_namespace_joins_enclosing_overload_set, cpp17/gnu_has_trivial_traits.
