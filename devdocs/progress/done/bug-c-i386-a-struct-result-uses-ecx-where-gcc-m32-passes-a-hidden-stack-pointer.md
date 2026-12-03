---
track: C
prio: 60
type: bug
status: done
found: 2026-12-03
found-by: claude-pxx
owner: claude-pxx
summary: "A pxx --target=i386 object returning a struct to gcc -m32 code returns garbage or crashes: pxx passes the hidden result pointer in ecx on both sides, the i386 SysV ABI pushes it as a hidden first stack argument that the callee pops (ret $4). Blocks the i386 long double mixed-link row."
---

# i386: a struct result uses ecx where gcc -m32 passes a hidden stack pointer

A pxx --target=i386 --emit-obj function that returns a struct, called from
gcc -m32 code, crashes or returns garbage:

```c
/* pxx half */  struct r3 { char c; double v; int i; };
                struct r3 mk(double v, int i) { struct r3 r = { 'm', v, i }; return r; }
/* gcc main */  struct r3 r = mk(6.5, 11); printf("%c %.3f %d\n", r.c, r.v, r.i);
```

gcc -m32 prints `m 6.500 11`; the pxx object prints `  0.000 0` (with a long
double member: SIGSEGV in `rep movsb`). pxx's i386 convention takes the
hidden destination in ecx on both sides (symtab.inc EmitAggregateDestStash,
ir_codegen386.inc's cdecl IR_CALL arm sets `mov ecx, eax`), so pxx-to-pxx
agrees. The i386 SysV ABI passes it as a hidden FIRST stack argument, returns
it in eax, and the callee pops it (`ret $4`).

Fix both halves for C-ABI procs (CProcUsesCAbi / ProcCdecl): callee reads the
pointer from [ebp+8], shifts its params by 4, returns it in eax and `ret 4`;
the caller pushes it as arg 0 and accounts for the callee's pop when it
restores esp. Indirect cdecl calls too. Row: c_long_double_mixed_link under
--target=i386 against gcc -m32 (it covers ld_make), plus a plain-double struct.

Found while landing i386 long double (bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc).

## Fixed — 2026-12-03

`I386SretOnStack(procIdx)` (symtab.inc) is the one predicate both sides ask:
i386, a C-ABI routine (ProcCdecl), returning through a hidden destination.

- Callee: the stash reads the pointer from [ebp+8] instead of ecx; the cdecl
  spill and va_start start the params 4 bytes later; the epilogue returns the
  pointer in eax and pops it with `ret 4`.
- Caller, cdecl IR_CALL arm: stores the pointer at [esp] below the arguments
  (args from [esp+4]) and reads the saved esp 4 bytes nearer, since the
  callee popped it. Indirect calls through a C signature push it last.
- pxx's own convention (non-C routines) keeps ecx.

Rows (test-core): c_srx386 (pxx object + gcc -m32 main, both directions,
direct and through a function pointer, 16- and 8-byte structs) and c_ldml386
(the long double mixed-link source on i386). test-i386 green.
