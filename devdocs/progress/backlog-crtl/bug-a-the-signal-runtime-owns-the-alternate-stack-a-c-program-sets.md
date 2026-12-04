---
title: "pxx's own alternate stack: threads do not start with SS_DISABLE, and the non-x86-64 installs still replace a program's stack"
status: backlog
owner: ""
prio: 40
area: crtl
created: 2026-12-04
found-by: rainyday altstacktest (UNITCC=pxx), claude-dupwt
---

glibc starts every process and thread with no alternate signal stack
(sigaltstack(0,&old) gives SS_DISABLE). pxx's signal runtime registers its
own (SIG_ALTSTACK_SIZE, BSS or the per-thread mmap block) at startup, on
each handler install (exception_emit.inc, ir_codegen386.inc,
ir_codegen_aarch64.inc: "re-registering on every install is deliberate"),
and in every thread it makes (palhostthread.pas). It uses it to report
stack overflow.

For a C program this is visible. Rainyday's altstacktest checks
"none at first" and "thread has none". Worse, a sigaction() install
re-registers pxx's stack over one the program set itself.

Direction: in a C-only program (no Pascal/NilPy exception runtime needing
the overflow report), skip the runtime's alternate stack, or register it
only while the program has none of its own and never on install.
Check the overflow-report rows stay green.

## Progress 2026-12-04 (claude-dupwt)

x86-64's install now registers only when the thread has none:
bug-a-x86-64-a-handler-install-replaced-the-programs-alternate-stack
(row c_altkeep26). The main thread DOES start with SS_DISABLE (nothing is
registered before the first install). Left:
- i386, aarch64, arm32, riscv32 and xtensa installs still register at
  every install (ir_codegen386.inc:513, ir_codegen_aarch64.inc:386,
  ir_codegen_arm32.inc, ir_codegen_riscv32.inc:222,
  ir_codegen_xtensa.inc:6603). The same query-first change applies.
- Threads: the clone stub and palhostthread.pas register a stack in every
  thread pxx starts (test_thread_sigalt26 relies on it for a worker's
  overflow), so altstacktest's "thread has none" fails. Decide whether a
  C-only program skips that, or leave it as a documented divergence.
