---
title: "gas: conditional assembly, comparisons, quoted macro arguments"
status: done
owner: claude-dupwt
prio: 45
area: asm
created: 2026-12-05
found-by: pxx2's GRUB 2.14 i386-pc census
---

gasfront had no `.if` at all (GRUB machdep.S: `.if END-BEG > 0` in a
recursive macro). Added .if/.ifeq/.ifne/.ifdef/.ifndef/.else/.elseif/.endif
as a stack (a skipped level skips nested ones and does not evaluate them),
the comparison operators == != <> < > <= >= (true is -1, as gas) and && ||
in the expression evaluator, and gas's removal of the quotes around a quoted
macro argument (`ent "(\beg+1)" \end`). .ifdef looks a symbol up without
creating it. Row gas_cond, byte-identical to gcc -c.
