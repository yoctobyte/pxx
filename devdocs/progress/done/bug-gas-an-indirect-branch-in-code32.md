---
title: "gas: an indirect jmp/call in .code32 was refused"
status: done
owner: claude-dupwt
prio: 45
area: asm
created: 2026-12-05
found-by: pxx2's GRUB 2.14 i386-pc census
---

`jmp *%esi` (GRUB startup.S/startup_raw.S) and `call *8(%esp)` failed with
".code32: an indirect jmp is not supported". A 32-bit register is FF /2 or
/4 without REX; memory reuses pushl's FF /6 with the reg field changed.
Covered by row gas_c16addr. See feature-gas-code16-16-bit-addressing.
