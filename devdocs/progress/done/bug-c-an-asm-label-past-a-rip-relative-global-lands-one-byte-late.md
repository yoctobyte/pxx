---
slug: bug-c-an-asm-label-past-a-rip-relative-global-lands-one-byte-late
title: "An asm label past a rip-relative global operand lands one byte late"
track: C
prio: 30
type: bug
blocked-by: []
status: done
owner: claude-pxx
created: 2026-12-07
summary: "DONE 2026-12-07: x86-64 GNU asm (file-scope and statement) resolved its numeric labels against the BUFFERED layout, where a global operand is the 8-byte absolute form (ModRM 04 SIB 25 disp32); the blit's EmitGlobRef writes the 7-byte rip-relative form, so every label displacement crossing it pointed one byte late. One blit (AsmBlitBuffered) now records each byte's final code offset and re-writes every label displacement in the span from the final layout. Reported by the Rainyday session (NNT build)."
---

# The measurement (reported by the Rainyday session, reproduced 2026-12-07)

```c
long g;
__asm__(".text\n.globl probe\nprobe:\n  call 2f\n  mov g(%rip), %rax\n2:\n  pop %rax\n  ret\n");
```

`--emit-obj`, objdump: `e8 08 00 00 00  call probe+0xd` -- the `ret`, one byte
past `pop %rax`. The mov is emitted as 7 bytes and was counted as 8. The
same shape in an inline-asm STATEMENT (`lea 1f(%rip)`, `call 2f` past
`mov g(%rip), %rcx`) is off the same way: both go through the same buffer
and the same rewrite. A run of the test below segfaulted.

# Cause

AT&T templates are encoded into AsmBytes before the code position is known,
so a global operand is buffered as the ABSOLUTE `[disp32]` form with a
placeholder and an AsmGlobFix entry. Labels are placed and resolved in that
buffer. At the blit, EmitGlobRef rewrites the operand to rip-relative (drops
the SIB byte) -- correct for a PIE, and invisible unless a label displacement
crosses it.

# Fix

`AsmBlitBuffered` (asmatt.inc), the one blit for IR_ASM and C file-scope
asm: records the final code offset of each buffered byte, and re-writes
every label displacement of the span (kept in AsmLblFix* by
AttResolveLabels) from the final layout. The operand stays rip-relative.

Test c_asm_label_past_a_rip_global (gcc): forward call, forward jmp,
backward jne and `label(%rip)` crossing rip-relative globals, at file scope
and in a statement. Existing asm rows unchanged.

## Log
- 2026-12-07 -- reported by Rainyday; reproduced; fixed (claude-pxx).
