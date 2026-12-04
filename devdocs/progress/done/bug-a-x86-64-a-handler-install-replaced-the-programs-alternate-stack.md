---
title: "x86-64: a signal-handler install replaced the program's own alternate stack with pxx's"
status: done
owner: claude-dupwt
prio: 60
area: codegen-signals
created: 2026-12-04
found-by: rainyday altstacktest (UNITCC=pxx); claude-dupwt reproduced with strace
---

The signal runtime's install stub (EmitSignalRuntime, ir_codegen.inc)
called sigaltstack with pxx's 32 KiB BSS buffer at EVERY install. A C
program that set its own stack and then called sigaction() with SA_ONSTACK
lost it. The handler ran on pxx's buffer, uc_stack named pxx's, a stack
overflow was not caught on the program's stack, and a forked child saw
pxx's. strace showed sigaltstack({0x41a068, 32768}) right after the
program's own "read back".

Fix: the install first queries the thread's alternate stack (into the
same stack_t) and registers pxx's only if ss_flags has SS_DISABLE. A
Pascal program has none of its own, so its first install registers as
before. Every later install now costs one query.

Rainyday's altstacktest on the host: from five FAILs (on the alternate
stack, uc_stack, overflow caught, thread has none, fork keeps it) to one
("thread has none", which stays on
bug-a-the-signal-runtime-owns-the-alternate-stack-a-c-program-sets).

Heap lock: the async-refusal check knows pxx's buffer bounds only. A C
handler on the program's own stack that re-enters the heap is granted the
reentrant lock, the residual the EmitHeapLockSlowStub note already records
for clone threads. A missed diagnosis, not a new wrong answer.

Test: row c_altkeep26 (test/c_sigaltstack_survives_a_handler_install.c)
vs gcc; on the old compiler "kept/on it/uc_stack" are all 0. Still green:
test_signal_altstack26, test_thread_sigalt26 main+worker,
test_stack_ovf_raise26, the test_ts_hl_diag26/async-refusal rows, the
signal block around them, c_saflg26.
