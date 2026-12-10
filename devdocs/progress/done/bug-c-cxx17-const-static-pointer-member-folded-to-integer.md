---
title: "C++17: a const static pointer member was folded to an integer, then &((-1))"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: a const static pointer member was folded to an integer, then &((-1))

gcc tree-ssa-threadedge.cc: `const basic_block jt_state::BB_MARKER = (basic_block) -1;`
then `m_blocks.safe_push (BB_MARKER)` (a const T& parameter). The emitter folded
every const static data member with an initializer to its value, a pointer too,
so the argument became `&((-1))`, and the C stage stopped with IR_UNSUPPORTED kind
6 (AN_NEG).

Fix: CxgFoldedConstMember folds only integral and enum members. CxgAddr gives a
folded constant a temporary to take the address of, so `static const int N = 7`
bound to a reference also lowers.

Test: cpp17/const_static_member_pointer_by_reference (fails on the old compiler).
