---
slug: bug-cxx17-va-list-parameter-mangled-with-crtl-tag
title: "A va_list parameter mangled as __pxx_va_elem, not the psABI's __va_list_tag"
track: C++
prio: 90
type: bug
status: done
created: 2026-12-11
found-by: claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11. crtl's va_list is struct __pxx_va_elem[1]; the mangler spelled the element type with that name, so `int sum (int, va_list)` was _Z3sumiPA1_13__pxx_va_elem where g++ has _Z3sumiP13__va_list_tag. A pxx object and a g++ object of gcc did not link (diagnostic_context::diagnostic_impl), which blocked bisecting pxx-built cc1 by swapping objects. CxbAbiIdent (cxx_abi_bridge.inc) mangles the global __pxx_va_elem as __va_list_tag; the C tag stays __pxx_va_elem. Reviewed by pxx. Test test/cpp17/va_list_parameter_mangles_as_gxx.cpp calls sum through an asm label with the g++ name: the old binary fails with undefined symbol _Z3sumiP13__va_list_tag."
---
