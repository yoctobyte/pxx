---
slug: bug-cxx17-typeof-of-an-lvalue-was-a-reference
title: "__typeof__ (e) of an lvalue was a reference type, as decltype"
track: C++
prio: 99
type: bug
status: done
created: 2026-12-11
found-by: pxx2
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11. The C++ parser read __typeof__ (expr) as decltype (expr), so an lvalue operand gave T&. gcc's typeof never yields a reference. The cast `(__typeof__ (*p)) w` became a reference bind (`*p = &(*(int *)&w)`), so pxx's own __builtin_*_overflow macros (cpreproc.inc), which use that idiom, reported overflow and stored an address in C++. In pxx-built cc1, ira-color.cc's setup_allocno_priorities set every priority to INT_MAX, so 33 of pxx2's 122 -O0 compiles chose different registers. The parser now marks the operand (CtMarkTypeof), CxsDecltypeOf strips the reference for a marked node, and CxiNode carries the mark to template clones. Test test/cpp17/typeof_of_an_lvalue_is_not_a_reference.cpp (the old compiler segfaults on it); pxx2's /data/tmp/testtmp/my3/gen_/so4.cc now prints g++'s B 12000 0."
---
