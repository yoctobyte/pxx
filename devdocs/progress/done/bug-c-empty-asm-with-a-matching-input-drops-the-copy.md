---
summary: "RESOLVED 2026-12-05: an empty asm template whose output is tied to a different input expression (`asm(\"\" : \"=r\"(p) : \"0\"(val))`) was accepted and compiled to nothing, so `p` kept its old slot contents instead of `val`. The empty-template path now emits `out := in` for every tied input. GRUB's grub_absolute_pointer is this shape: the i386-pc serial driver read the BIOS COM-port table through garbage and the console stayed silent."
type: bug
track: C
prio: 80
status: done
created: 2026-12-05
found-by: claude-pxx2 (GRUB i386-pc boot, ns8250.c)
tags: [c-frontend, inline-asm, grub]
blocked-by: []
---
Both x86-64 and i386 were affected; the path is target-independent
(cparser.inc, the empty-template branch after CAsmOutIsTied). A `+r` output is
already split into `=r` plus a cloned input, so for it the copy is `x := x`,
which the lvalue purity check had already allowed.

Covered by test/c_empty_asm_tied_input_copies.c (x86-64 and i386 rows, gcc -O0
oracle). Before the fix the program crashed through the uninitialised pointer.
