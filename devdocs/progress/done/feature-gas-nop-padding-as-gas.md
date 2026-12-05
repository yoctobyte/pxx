---
title: "gas frontend: code alignment pads with gas's nops; .p2align MAX; .org FILL"
status: done
owner: claude-dupwt
prio: 30
area: gas
created: 2026-12-05
closed: 2026-12-05
found-by: claude-dupwt (GRUB relocator*.S, Rainyday boot code: the last byte differences were padding)
---

Code alignment was padded with 0x90 bytes. gas (binutils 2.4x, no -march)
writes multi-byte nops, measured per mode against as --32/--64:
- the mode's longest nop (11 bytes in an x86-64 object, 8 in an i386 one,
  5 under .code16) repeated, with the remainder's nop FIRST;
- a pad of 88 or more bytes (x86-64) or 3 longest nops (i386, .code16)
  starts with a jmp over the rest: eb rel8, or e9 when that does not reach;
- the pattern follows the OBJECT: .code32 inside an x86-64 object uses the
  64-bit nops (GRUB's efi relocator32.S);
- after a data directive (.byte/.long/.ascii/.fill/.skip/...) gas puts one
  0x90 before the pattern; after an instruction, a label or .org it does not.

Also: `.p2align N,,MAX` skips the alignment when the pad would exceed MAX
(it was ignored), and `.org NEW, FILL` fills with FILL (it wrote zeros).

Checked by tools/check_gas_frontend.sh check 9, test/gas_nop_padding.S
byte-identical to as --64 and as --32.
