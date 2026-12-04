---
title: "asm: segment-override memory operands (%cs:, %fs:0) and one-operand shifts were refused"
status: done
owner: claude-dupwt
prio: 50
area: asm
created: 2026-12-05
found-by: pxx2's GRUB i386-pc census (lnxboot.S, startup_raw.S, gdb idt.c)
---

The AT&T reader had no segment overrides at all: `movw %cs:(reg_edx -
start), %dx` (lnxboot.S), `movl %fs:0, %eax` (C TLS) and `%es:(%edi)` all
failed with "trailing text after the operands". Now `%seg:` before a memory
operand records the prefix (26/2E/36/3E/64/65), emitted ahead of the
instruction like lock/rep; an absolute address is allowed after it in C
inline asm too. As gas does, an override naming the default segment (ss
for a bp/sp base, ds otherwise) is dropped. The i386 text sink refuses an
override by name for now.

`sall %eax` (startup_raw.S): gas reads a lone shift operand as a shift by
one, D0/D1 /ext; the encoder required imm8 or cl.

i386 inline asm: `mov %%cs, %%ax` (GRUB gdb idt.c) could not be rendered
(AOP_SREG in AttRender386); a 16-bit register now gets the 66 gas writes.

Not matched on purpose: a .code32 absolute address stays the SIB no-base
form (gasfront.inc's header), one byte longer than gas's disp32/moffs.

Test: row gas_segovr (test/gas_segment_override_and_shift_by_one.S), .text
byte-identical to gcc -c across .code64/.code32/.code16.
