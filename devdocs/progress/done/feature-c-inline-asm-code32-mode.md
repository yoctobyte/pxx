---
title: "C inline asm: .code32/.code64 inside an x86-64 template (far return into compat mode)"
status: done
owner: claude-dupwt
prio: 20
area: cfront
created: 2026-12-04
closed: 2026-12-05
found-by: rainyday syscall32test (the last of its 114 user/ sources that pxx could not build)
---

Rainyday's user/syscall32test.c drops to 32-bit compat mode (`pushq $0x23;
leaq 1f(%rip),%rax; pushq %rax; lretq`), runs `.code32` code and comes back
with `pushl $0x33; pushl $2f; lret` and `.code64`. pxx refused `.code32`.

Now (asmatt.inc AttCode32, AttCode32Special):
- `.code32` / `.code64` switch the template's mode; a template must end in
  64-bit mode.
- The 64-bit encoder is kept. Its bytes mean the same in 32-bit code as long
  as there is no REX and no rip-relative operand, so an instruction that
  needs REX is refused by name, and so is `label(%rip)`.
- A named global in .code32 stays ABSOLUTE: TAsmGlobFix.Abs32 makes the
  IR_ASM replay (and cparser's file-scope one) call EmitGlobRef with
  GlobRefForceAbs, which keeps PICRefsAreRipRelative from rewriting it.
- Written here because their bytes differ: push/pop of a 32-bit register,
  push $imm (6A/68), lret (CB), and push $Nf/$Nb. That last one is a label's
  absolute address, which inline asm has no relocation for, so it is
  written position-independently as `call +0; addl $(N - ret), (%esp)`.
  That leaves the same dword on the stack and changes the flags, which gcc
  treats an x86 asm statement as clobbering anyway.

syscall32test builds with pxx and prints "ok (refused: #UD, as Intel)" on
plexus, as the gcc build does. test/c_inline_asm_code32_compat_mode.c (row
c_code32in26, -O0 and -O2) really enters compat mode on the host, stores a
computed value through `%ss:global` and returns. It goes through %ss because
Linux leaves %ds null in a 64-bit process. The gcc -no-pie build prints the
same.
