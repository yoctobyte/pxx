---
slug: bug-c-arithmetic-on-a-pointer-to-an-incomplete-struct-is-accepted
title: "Arithmetic on a pointer to an incomplete struct was accepted and stepped by 1 byte"
track: C
prio: 90
type: bug
status: done
created: 2026-12-11
found-by: claude-pxx2
owner: claude-pxx2
blocked-by: []
summary: "FIXED 2026-12-11. C 6.5.6 needs a complete pointee for pointer arithmetic; gcc refuses `p + 1` on a `struct S *` with S never defined. pxx's C stage accepted it and stepped by 1 byte. That hid a C++ emitter bug: a class reached only through pointers was emitted as `struct T;` alone, and a pxx-built cc1's ipa-icf-gimple read vec<ipa_jump_func> elements at byte offsets, so libiberty cp-demangle.c at -O2 crashed in ipa_vr::known_p. Now `+`, `-`, `+=`, `-=`, `++`, `--` and `p[i]` on such a pointer are refused (CRefuseIncompletePtrArith). Pointers to pointers and a struct completed before the use still compile. Rows parith_* in test/test_c_incomplete_object_refused.sh."
---
