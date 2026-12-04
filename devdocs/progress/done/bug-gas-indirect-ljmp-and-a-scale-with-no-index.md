---
title: "gas: ljmp/lcall *mem, `(%rsi, 1)` with no index, and `inb $port` with %al implied"
status: done
owner: claude-dupwt
prio: 55
area: asm
created: 2026-12-04
found-by: pxx2's GRUB 2.14 census (lib/i386/relocator_common.S, relocator16.S)
---

- `ljmp *mem` / `lcall *mem`: the indirect far forms, FF /5 and FF /3 on an
  m16:32 far pointer (no REX.W, as gas), in 32- and 64-bit code. Only the
  direct `$sel, $off` form existed, and it refused 64-bit code.
- `(%rsi, 1)`: gas reads a number after the base as a scale with no index
  register. It now parses as plain (%rsi) (a scale other than 1 is refused).
- `inb $0x92` / `outb $0x92` with the accumulator left out.

relocator32.S and relocator64.S now compile (x86_64-efi). relocator16.S
stops at 16-bit addressing in .code16, the i386-pc real-mode work in
feature-nodisx-grub-built-by-pxx.

Test: test/gas_grub_relocator_forms.S, row gas_grubrel.
