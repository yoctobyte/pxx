---
title: "gas frontend: a label difference across a gas frag takes the long form; xchg as gas encodes it"
status: done
owner: claude-dupwt
prio: 25
area: gas
created: 2026-12-05
closed: 2026-12-05
found-by: claude-dupwt (GRUB i386-pc cdboot.S/lnxboot.S, the last two differing from gas)
---

pxx is multi-pass, so by the second pass it knows every label and folded any
`L_a - L_b` in an instruction operand to a constant, then picked the short
encoding (disp8, imm8). gas folds such a difference only when both labels
are already defined in the same FRAG; otherwise it emits the long field
(disp16/disp32, imm16/imm32) and fixes the value up later. Measured against
as --32: a relaxable jmp/jcc, an alignment (.p2align N with N >= 1, .balign)
and an .org end a frag; a call, loop, .skip, .p2align 0, a .code switch and
a section switch away and back do not. A forward reference was already long.

pxx now keeps a frag number per section, stamps it on each label and on `.`,
and, while it rewrites an INSTRUCTION operand (not data, not equates), folds a
difference only within one frag. The value is unchanged: the fixup resolves
it in the same section without a relocation.

Also xchg between registers: gas puts the first (source) operand in
ModRM.reg (pxx had them swapped), and an exchange with the accumulator is
90+r with the other register's REX.B (66 96, 49 91); `xchg %rax,%rax` is 90,
while `xchg %eax,%eax` in 64-bit code stays 87 c0. GRUB lnxboot.S.

GRUB i386-pc: all 16 of its 32-bit .S files byte-identical to gas in .text
and relocations (efiemu.S is -m64). Checked by check_gas_frontend.sh check
10, test/gas_label_difference_frags_and_xchg.S against as --64 and --32.
