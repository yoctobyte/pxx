---
slug: bug-c-a-narrow-return-value-is-not-extended-after-a-call
title: "A _Bool/char/short call result is used with the callee's garbage upper bits"
track: C
prio: 90
type: bug
status: done
created: 2026-12-11
found-by: frank-user (cc1 linked from pxx and g++ objects: x86_maybe_negate_const_int saw mode_signbit_p true, `subq $8` became `addq $-8`)
owner: pxx2
blocked-by: []
summary: "FIXED 2026-12-11. The SysV x86-64 psABI defines only %al for a _Bool/char return and %ax for a short; gcc and g++ leave the rest of %rax as garbage. pxx tested or widened the whole register (`call ...; test %rax,%rax`), so a call into gcc/g++/libstdc++ code returning a narrow type misbehaved. IREmitNode is now a wrapper around IREmitNodeBody: after a C call (IR_CALL / IR_CALL_IND / IR_VIRTUAL_CALL) on x86-64 whose return type is 1 or 2 bytes it emits movzx/movsx from %al/%ax. 32-bit returns were already right. Test test/c_narrow_call_result_is_extended.c (hand-written callees that leave garbage; rc 42, gcc too). Still open: (1) other targets (i386, aarch64, riscv) not checked; (2) a function whose body comes from file-scope __asm__ loses its prototype's return type (Procs RetType tyUnknown), so its direct calls are not extended; (3) the argument side: clang relies on callers extending _Bool/char/short ARGUMENTS to 32 bits, not checked."
---
