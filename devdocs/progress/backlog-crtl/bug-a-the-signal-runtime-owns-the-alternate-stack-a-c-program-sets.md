---
title: "A C program built by pxx does not start with SS_DISABLE: the signal runtime registers its own alternate stack"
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
