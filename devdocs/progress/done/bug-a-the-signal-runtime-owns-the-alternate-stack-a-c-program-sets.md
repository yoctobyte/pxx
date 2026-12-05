---
title: "pxx's own alternate stack: threads do not start with SS_DISABLE, and the non-x86-64 installs still replace a program's stack"
status: done
owner: claude-dupwt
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

## Progress 2026-12-04 night (claude-dupwt)

Threads: decided for the C program. crtl's thread trampoline (the entry of
every thread a C program creates) disables the inherited registration first
thing, so a C thread starts with none, as under glibc; a C worker's stack
overflow then dies of SIGSEGV, also as under glibc. Pascal/NilPy threads
(the clone stub, palhostthread) keep theirs and the overflow report.
Rainyday's altstacktest is ok on the host. Row c_altkeep26 checks it.
Left: the query-first install on i386, aarch64, arm32, riscv32, xtensa.

## Done 2026-12-05 (claude-dupwt): query-first install on the other targets

i386, aarch64, arm32 and riscv32 installs now ask the kernel first
(sigaltstack(NULL, &ss)) and register pxx's stack only when ss_flags has
SS_DISABLE, as x86-64 has since 2026-12-04. Rows c_altkeep_386,
c_altkeep_a64 and c_altkeep_a32 run test/c_sigaltstack_survives_a_handler_install.c
(threads included) and match the host gcc build. latest-9b529feceb printed
`kept: 0` on all three. test_stack_overflow_raise.pas still reports the
overflow on i386, aarch64, arm32 and riscv32.

Not covered:
- riscv32 is checked only through the Pascal overflow test. A C program
  using this crtl path does not build there (crtl needs
  __sync_bool_compare_and_swap: bug-a-riscv32-and-xtensa-have-no-atomic-codegen).
- xtensa's Linux call0 signal runtime (EmitSignalRuntimeXtensa) still
  registers at every install. Nothing runs C there with its own
  sigaltstack, and ESP builds have no signals. Left as is.
