---
slug: feature-c-naked-functions-and-file-scope-code-asm-on-i386
track: C
prio: 45
type: feature
status: backlog
owner: unassigned
created: 2026-12-05
found-by: claude-dupwt (MicroPython v1.24.1 unix port, MICROPY_FORCE_32BIT, py/nlrx86.c)
tags: [cfront, i386, asm, naked]
summary: "`__attribute__((naked))` is refused off x86-64 ('supported on x86-64 only so far'), because a naked body is lowered as file-scope asm (CFsaEmitCode), and that assembles code only on x86-64 and xtensa: any other target falls into the xtensa path. MicroPython's i386 NLR (py/nlrx86.c nlr_push, naked under gcc >= 8) needs it; without it, the fallback assumes the prologue is exactly push ebp / mov ebp,esp and undoes it with one pop, which pxx's prologue is not. The scratch build used -DMICROPY_NLR_SETJMP=1 instead, which costs the native/viper emitters (7 tests: x86 native code calls nlr_push directly and has no setjmp arm)."
---

# Naked functions and file-scope code asm on i386

## What is missing

- CFsaEmitCode: `x86 := TargetArch = TARGET_X86_64`; i386 needs the same
  arm, with AttEncodeTemplate in 32-bit mode.
- CFsaResolveCalls: `jmp name` / `call name` to a function in ANOTHER object
  (nlr_push_tail lives in py/nlr.c). x86-64 rewrites the six-byte slot to
  `call/jmp [rip+GOT]`. i386 has no rip-relative form, and the PC-anchor form
  the C call uses (EmitExternalIndirectCall) needs a free register, which a
  naked body cannot promise (nlr_push holds the nlr_buf in edx and the
  return eip in eax). For --emit-obj the right relocation is a plain
  `jmp rel32` with R_386_PC32 (or R_386_PLT32) against the symbol: no
  register, the linker resolves a local definition directly. That is a new
  relocation kind in the i386 writer (ObjBuildTextRelocs386): today a
  PC-relative external site means "anchor + GOT slot".
- The x86-64-only refusal in ParseCSubroutine then becomes x86-64 or i386.

## Test

nlrx86.c's shape: a naked function that stores registers through its stack
argument and `jmp`s to a C function in another object; run it as gcc -m32
links it. Then MicroPython's i386 port without MICROPY_NLR_SETJMP: the 7
native/viper tests should pass.
