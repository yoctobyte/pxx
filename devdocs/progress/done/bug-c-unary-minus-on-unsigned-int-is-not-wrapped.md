---
summary: "RESOLVED 2026-12-04: C `-u` on an unsigned char/short/int negated the full register, so `-(unsigned)7` read 0xfffffffffffffff9 rather than 0xfffffff9 once widened or compared (gcc: 0xfffffff9). AN_NEG now masks an unsigned 8/16/32-bit result in C, like AN_NOT. Found by the constant-fold differential (19 of its 1,500 lines)."
type: bug
track: C
prio: 70
status: done
created: 2026-12-04
found-by: claude-pxx (c_constant_fold_matches_gcc)
tags: [c-frontend, integer-semantics]
blocked-by: []
---
Shapes like `x & -x` and `-n % m` on unsigned values. C only (CProgramMode);
Pascal keeps its own promotion. Covered by c_constant_fold_matches_gcc.
