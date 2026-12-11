---
slug: bug-cxx17-explicit-call-of-implicit-nontrivial-dtor-did-nothing
title: "p->~T () on a class with an implicit but non-trivial destructor did nothing"
track: C++
prio: 95
type: bug
status: done
created: 2026-12-11
found-by: pxx2, claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11. Sema turns a destructor name with no declared destructor into a pseudo-destructor call, and CxgCallExpr emitted ((void)0) for every such call, also when the class's implicit destructor is non-trivial (a base or member has a destructor). It now calls the class's destructor (CxgDtorCall, which makes the implicit one) when CxgNeedsDtor says so; a scalar or trivial class stays a no-op. The call is non-virtual, as for the exact type T in ggc_delete. Found in pxx-built gcc cc1: ggc_delete (ipa_edge_args_sum) never ran ~call_summary, so the edge-removal hook stayed registered on freed GC memory and cgraph_node::release_body crashed (a4.c `return puts (\"hi\")`, pxx2's two-callers k2.c, likely the Aborted class). Test test/cpp17/explicit_call_of_implicit_nontrivial_dtor.cpp; old pxx printed 0 0 for 1 2."
---
