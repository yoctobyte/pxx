---
slug: bug-c-a-dereferenced-function-pointer-used-as-a-value-is-loaded
title: "*fp used as a value loads through the function pointer instead of decaying"
track: C
prio: 85
type: bug
status: done
created: 2026-12-11
found-by: pxx (libcody server.cc for cc1plus)
owner: pxx2
blocked-by: []
summary: "FIXED 2026-12-11. In value context `*fp` on a function pointer or function is the function designator, which decays back to the same pointer (C11 6.3.2.1p4, 6.5.3.2p4). pxx built a real AN_DEREF load, so `p = *add1;`, `p = *get (f);` and `p = *p;` stored code bytes as a pointer and the next call crashed; through the C++ frontend (libstdc++ tuple<..., int (*) (...)>'s `_M_head_impl = (*forward ((*h)))`) the C stage refused the assignment as struct-vs-scalar. Calls were right only because the call path strips derefs. Unary * now yields its operand when the operand has its own call signature (CNodeProcSig); a pointer to a function pointer has none until dereferenced, so `*pp` still loads. Test test/c_deref_fnptr_as_value.c (rc 42, gcc too)."
---
