---
title: "i386: a C call that returns twice restored esp from a slot a later call had reused"
status: done
owner: claude-dupwt
prio: 30
area: codegen-i386
created: 2026-12-05
closed: 2026-12-05
found-by: claude-dupwt (MicroPython v1.24.1 unix port, i386, nlrx86.c by pxx: 334 tests crashed on any exception raised from C)
---

A C (cdecl) call on i386 saves the caller's esp at `[esp+argBytes]`, just
above the argument block, and reloads it from there after the call. A callee
that returns twice -- MicroPython's naked `nlr_push`, any setjmp-alike that is
not pxx's own stub (which takes the internal-call path) -- comes back after
the caller has made other calls from the same esp, whose arguments are
written over that slot: `[1,2]+(3,)` crashed with esp = 3.

Fix (the x86-64 IR_CALL_IND answer, IRCallKeepRsp): on i386 every C-ABI
IR_CALL gets a 4-byte frame slot; the call writes the saved esp there as well
and restores esp from it (plus the alloca base when there is one).
Pascal bodies are unchanged (CProgramMode).

Test test/c_i386_returns_twice_restores_esp.c, row c_rtwice386, equal to gcc
-m32. MicroPython i386 with pxx's own nlrx86.c, linked as a PIE: 893 passed,
10 failed, all among gcc -m32's 12.
