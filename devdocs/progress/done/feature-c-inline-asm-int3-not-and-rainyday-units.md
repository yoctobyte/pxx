---
title: "C inline asm: int3, ud2, ~, AVX moves, globals as operands, \"m\" array inputs; <ucontext.h>"
status: done
owner: claude-dupwt
prio: 65
area: cfront
created: 2026-12-04
found-by: rainyday's user/ unit tests built with pxx (ptracetest, avxtest, panictest, syscall32test)
---

- int3 (CC) and ud2 (0F 0B) in both x86-64 encoders and on i386;
  vzeroupper/vzeroall. ptracetest stops its child on an int3.
- `~` (bitwise not) in immediate and displacement expressions:
  panictest's `andq $~0x4000, (%rsp)`.
- vmovdqu/vmovdqa/vmovups/vmovaps, load, store and register forms, xmm
  and ymm, through the existing VEX emitter (vmovupd/vmovapd were there but
  not in the AT&T mnemonic list). avxtest.
- A global variable named as an operand: `sym(%rip)`, `sym+N(%rip)` and bare
  `sym`, as the Intel parser's AOP_GLOBAL (EmitGlobRef picks rip-relative or
  absolute). `mov $imm, global` too (not the 16-bit form). Locals,
  functions and thread-locals are still refused by name.
- An "m" INPUT naming an array (`"m"(buf)`) is bound by address. Before,
  it copied the decayed pointer, truncated to the element width, and the
  template read that temporary; an 8-byte local array took the own-slot
  shortcut and left its address carrier unfilled.
- <ucontext.h> (the types; getcontext and friends are not declared, since
  crtl has none) and greg_t/NGREG in <sys/ucontext.h>: panictest.

Rainyday on the host as root: ptracetest, panictest and avxtest ok, as
gcc's. 113 of its 114 user/ sources build; syscall32test needs `.code32`
(feature-c-inline-asm-code32-mode).

Test: row c_iasm26 (test/c_inline_asm_int3_ud2_not_vex_globals.c) vs gcc
-no-pie at -O0/-O2 and on i386.
