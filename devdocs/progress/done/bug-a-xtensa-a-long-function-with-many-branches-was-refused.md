---
slug: bug-a-xtensa-a-long-function-with-many-branches-was-refused
track: A
prio: 30
type: bug
status: done
created: 2026-12-30
summary: "xtensa: a long function with many branches near the jump range stopped with 'forward-jump relaxation did not settle in 4 passes'."
---

# xtensa: a long function with many branches was refused

A forward jump or branch that cannot reach its label is widened and the body is emitted
again. Widening one can push another out of reach, so a long body needs several passes; the
compiler gave up after four. Slots only ever widen, so the loop always settles. The limit is
60 now.

Found by a random C program (gen4 seed 63041), which matches gcc now. No row: the program is
large and its shape depends on code size.
