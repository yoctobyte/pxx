---
slug: bug-cxx17-class-temporaries-in-cond-arms-and-member-access
title: "A ?: built in place destroyed both arms' temporaries; f().m never destroyed f()'s object"
track: C++
prio: 99
type: bug
status: done
created: 2026-12-11
found-by: pxx2, claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11. Two destructor bugs in gcc's fold-const.cc tree_nonzero_bits, behind pxx2's -O0 Aborted class (glibc double free from ~wide_int_storage, called from convert_to_integer_1). (1) A class ?: built in place (CxgInitInto) put each arm's temporaries on the full-expression list, so `neg_p (s) ? rshift (n, -s) : lshift (n, s)` destroyed the -s it never made. Each arm now destroys its own temporaries inside the arm (CxgCondArmsInto). (2) A member of a class prvalue, `bit_and (a, b).p`, evaluated the call into a bare slot that was never destroyed; it is now a full-expression temporary (CxgObjTempInto). Also an if/while condition's temporaries are destroyed before the branch runs (CxgCondText), not left to a later statement that a return skips. Test test/cpp17/returned_class_temporaries_destroyed_once.cpp: every return shape of tree_nonzero_bits on a heap-owning type; the old compiler segfaulted on it."
---
