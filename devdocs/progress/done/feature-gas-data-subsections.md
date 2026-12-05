---
title: "gas: `.data N` / `.text N` subsections"
status: done
owner: claude-dupwt
prio: 35
area: asm
created: 2026-12-05
found-by: pxx2's GRUB 2.14 i386-pc census
---

`.data 1` was refused. GRUB's gdb/i386/machdep.S builds its trap vector in
`.data 1` and puts nothing else in .data. pxx lays bytes out in source
order, which equals gas's subsection order whenever a section is filled in
one subsection only, so the number is accepted and each section records the
subsection that filled it; a second subsection with bytes is refused by name
("subsection ordering is not supported") rather than laid out wrong.
Row gas_c16addr covers the accepted case.
