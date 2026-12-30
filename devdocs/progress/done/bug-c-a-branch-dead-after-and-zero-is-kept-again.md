---
prio: 45
type: bug
status: done
---

# C: `if (x)` after `x &= 0` was kept again

Fixed 2026-12-30. Reported by Track T (recheck 74b), since 96fc6ff681: a node that is target and
operand at once was refused, the killing statement's own included. Its right
side is a literal 0 by then, so nothing reads it any more.

Test: test/c_a_dead_branch_after_and_zero_calls_nothing.c.
