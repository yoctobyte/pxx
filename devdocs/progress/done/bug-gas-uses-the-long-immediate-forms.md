---
title: "gas: a symbol in a 16/8-bit immediate was refused, and the long immediate forms made .S output bigger than gas's"
status: done
owner: claude-dupwt
prio: 50
area: asm
created: 2026-12-05
found-by: pxx2's GRUB i386-pc census (cdboot, diskboot, lnxboot, drivemap_int13h, mmap_helper; boot.S's .org)
---

1. `movw $notification_string, %si` (and `$(sym - start)`, `cmpw $sym, %ax`,
   `movb $sym, %al`) failed with "an operand names a symbol, but its field
   is narrower than 32 bits": the fixup search looked only for the 4-byte
   placeholder. A 16- or 8-bit immediate is the instruction's last field,
   so its placeholder's low bytes are found there and get a 2- or 1-byte
   fixup (R_X86_64_16 / R_X86_64_8), in every .code mode.

2. Outside .code16 the gas front never used gas's short forms: 81 /r with a
   constant that fits a byte (83 ib), shift/rotate by a constant 1 (D0/D1),
   or the accumulator form (04+8r / 05+8r) for al/ax/eax/rax with a full-
   width immediate; .code16 lacked the accumulator form. GasShortForms runs
   on every gas instruction (not the shared encoder, so compiled code is
   unchanged). REX.B (r8) keeps the ModRM form, as gas does.

Left: R_X86_64_32S where gas writes R_X86_64_32 for a symbol in a 32-bit
operand in .code64 (pre-existing; same value below 2 GB). boot.S still
reports `.org moves backwards`; the census's next blocker for 7 files is
16-bit addressing (`(%si)`, `6(%bp)`), the real-mode work.

Test: row gas_shortf (test/gas_short_forms_and_16bit_immediates.S), .text
byte-identical to gcc -c in all three modes. The 31 gas/.S rows pass.
