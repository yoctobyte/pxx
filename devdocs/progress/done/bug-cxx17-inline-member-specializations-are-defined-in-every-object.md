---
title: "cxx17: an inline explicit specialization of a member is exported from every object"
status: done
area: cxx17
created: 2026-12-23
prio: 95
---

`template <> template <> inline bool is_a_helper <rtx_insn *>::test (...)` in
gcc's rtl.h was a strong global in each object, so gcc 15.2's generator
programs did not link ("multiple definition"). Since 385feb7c85, which exports
explicit specializations of members of class template instances; that is right
for non-inline ones only. Inline and constexpr ones are local again.

Test: test/cpp17/two_objects_using_a_locale_facet_link.cpp (both objects now
have such members).
