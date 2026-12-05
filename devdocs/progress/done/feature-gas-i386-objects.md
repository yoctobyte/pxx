---
title: "gas frontend: --target=i386 writes ELF32 i386 objects"
status: done
owner: claude-dupwt
prio: 40
area: gas
created: 2026-12-05
closed: 2026-12-05
found-by: pxx2 (GRUB i386-pc: every .S was assembled as an x86-64 object; the link failed)
---

`.S/.s` sources were x86-64 only: under `--target=i386` pxx refused, and a
driver that did not pass the target (Rainyday's pxxcc.py) got x86-64 objects
that failed only at the link ("i386:x86-64 ... incompatible").

Now `--target=i386` writes what `as --32` writes:
- an ELF32 EM_386 ET_REL with `.rel` sections (REL, the addend stored in
  the section bytes) and 16-byte symbols and 40-byte section headers;
- every pass starts in `.code32`, and `.code64` in such an object is an error;
- relocation types R_386_32 / PC32 / 16 / PC16 / 8, mapped from the fixup
  kinds the x86-64 writer already chose. A relocation an i386 object cannot
  hold is an error naming its section.

Also, in both object classes, as gas does:
- a `call` or a rip operand that names a GLOBAL symbol keeps its relocation
  even when the symbol is in the same section (the symbol may be preempted);
  relaxed jmp/jcc and local labels are still resolved. GRUB startup_raw.S
  and the long-standing Rainyday trampoline difference.
- `.code32` `inc`/`dec` of a register take the one-byte 40+r/48+r forms
  (GRUB lib/i386/setjmp.S).
- the 81 -> 83 short immediate (and C1 -> D1, 68 -> 6A) is no longer
  blocked by a symbolic MEMORY operand, only by a symbolic immediate
  (GRUB diskboot.S `cmpw $0, 8(%di)`).

GRUB i386-pc, replayed from pxx2's build log (gcc -E then pxx, against
gcc -c): 14 of 17 `.S` files byte-identical in .text and relocations. Left:
cdboot.S and lnxboot.S, where gas keeps the LONG form for an operand that is
a symbol expression it cannot fold when it reads the line (a forward or
cross-frag difference, `subw $(L_normalize - start), %bx`) and pxx, which
knows the value from its earlier pass, picks the short one; the sizes are
fixed by `.org`, so the boot images are the same length. efiemu.S is -m64
code, so it is an x86-64 object (the driver must pass the target).

Checked by tools/check_gas_frontend.sh check 8, test/gas_i386_objects.S
against as --32 (ELF class, .text, .data, relocations).
