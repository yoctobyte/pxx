---
title: "gas: .code16 16-bit addressing, pusha/popa, string ops with operands, segment push/pop, far and near indirect branches"
status: done
owner: claude-dupwt
prio: 50
area: asm
created: 2026-12-05
found-by: pxx2's GRUB 2.14 i386-pc census
---

GRUB's i386-pc real-mode .S (boot.S, cdboot, diskboot, lnxboot,
drivemap_int13h, mmap_helper, startup, reboot_trampoline, relocator16)
used forms gasfront refused or mis-encoded:

- 16-bit addressing `(%si)`, `6(%bp)`, `-300(%bp,%si)`, `sym(%bx)`: rides
  the encoder as an absolute placeholder and GasCode16Fix writes the real
  ModRM (rm 0..7, mod 00/01/10 by displacement; a symbol gets disp16 with
  R_X86_64_16).
- `pusha`/`popa` (w/l), `lodsb (%si), %al` (operands checked and dropped,
  a non-ds source override kept), `push/pop %ds` and the other segment
  registers (was silently encoded as a MEMORY push).
- `lcall *%cs:off`, `jmp *(sym)`, `calll *%eax` in .code16, and `jmp *%esi`
  / `call *8(%esp)` in .code32 (bug-gas-an-indirect-branch-in-code32).
- Branch relaxation now runs in .code16 too: gas's 2-byte EB/7x where it
  reaches, so boot.S's first `jmp` is EB and its `.org`s fit.

pxx2's GRUB i386-pc census: 48 failing files -> 0. boot.S without its
`.org` lines is byte-identical to gas. Rows gas_c16addr and gas_cond.
