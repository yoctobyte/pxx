---
title: "C inline asm: callq *%reg, div/idiv, and an input tied to an earlyclobber output"
status: done
owner: claude-dupwt
prio: 60
area: cfront
created: 2026-12-04
found-by: pxx2's GRUB 2.14 x86_64-efi census (backtrace.c, mpih-div.c, mpih-const-time.c)
---

- `callq *%rax` / `jmp *%r11`: the indirect call and jump through a 64-bit
  register (FF /2, FF /4, REX.B for r8-r15). A memory operand is refused by
  name. GRUB's lib/i386/backtrace.c.
- `div`/`idiv` with an AT&T suffix (`divq %4`): AsmDispatch encoded them,
  only the AT&T mnemonic list left them out. libgcrypt's longlong.h
  udiv_qrnnd.
- An input TIED to an "=&r" earlyclobber output (longlong.h sub_ddmmss /
  add_ssaaaa: `"=&r"(sl) ... "1"(al)`) was refused on the belief that gcc
  refuses it. gcc accepts it: the `&` keeps the other inputs out of that
  register, and the tied input is its starting value. pxx gives every
  operand its own register anyway, so the refusal simply goes.

Test: row c_grubasm26 (test/c_inline_asm_longlong_ssse3_sha_indirect_call.c)
against gcc -O2, at -O0 and -O2.
