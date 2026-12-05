---
title: "C inline asm on i386: rep prefixes, string ops, port I/O, bsr/bsf, pushfl, cli/hlt, rdtsc, calll *reg"
status: done
owner: claude-dupwt
prio: 55
area: cfront
created: 2026-12-04
found-by: pxx2's GRUB 2.14 i386-pc census (rp6-pc: 48 files left after its C fixes)
---

i386 inline asm goes through a text sink (AT&T -> Intel lines ->
asmtext_386), so an instruction needs both AttKnows386 and the encoder.
Added:
- rep/repe/repz/repne/repnz: before a string op the two go out as one line
  (`rep stosb`), movs/stos/lods/cmps/scas in b/w/l; before anything else
  (libgcrypt longlong.h's `rep;bsfl`, i.e. tzcnt) as a bare prefix line. The
  i386 path refused every rep (16 libgcrypt files, 19 with the tzcnt form).
- in/out b/w/l through dx or an imm8 port (GRUB's grub_inb..grub_outl,
  PCI config, CMOS, the floppy stop).
- bsr/bsf, cli/sti/hlt, pushf(l)/popf(l), rdtsc/rdtscp, rdmsr/wrmsr, rdpmc,
  wbinvd/invd, pause, and `calll *%reg` / `jmpl *%reg`.
- xchg reg,reg was there; GRUB's PIC grub_cpuid (`xchgl %%ebx, %1`) now
  reaches it.

GRUB i386-pc census rows rerun with this compiler: 48 failing -> 12. The 12
are the real-mode .S (16-bit addressing, .org backwards, 16-bit symbol
fields, .data subsections, .code32 indirect jmp), lnxboot/startup_raw
operand forms and idt.c's lidt operand: feature-nodisx-grub-built-by-pxx.

Test: row c_i386pc26 (test/c_inline_asm_i386_grub_pc.c) against gcc -m32
at -O0 and -O2; the privileged instructions are compiled, not run, and
their bytes were checked against gcc's (objdump).

2026-12-05: also sgdt/sidt/lgdt/lidt on a descriptor operand (gdb idt.c),
written without a size keyword; `mov %%cs, %%ax` renders a segment register.
