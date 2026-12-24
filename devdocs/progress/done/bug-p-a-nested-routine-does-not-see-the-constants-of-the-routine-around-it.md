---
slug: bug-p-a-nested-routine-does-not-see-the-constants-of-the-routine-around-it
track: P
prio: 60
type: bug
status: done
created: 2026-12-24
owner: claude-dupwt
summary: "constants declared in a routine were invisible to its nested routines"
---

# A nested routine does not see the constants of the routine around it

Nested routines are lifted to unit level, and the enclosing routine's constants
were not carried along: the name was unknown, or silently an outer constant of
the same name. Scalar constants are now declared again at the head of the
lifted routine, typed constants are captured by reference like variables. Also:
of a string and a set constant of one name, the nearer one is used.

1680 programs (one value name declared as every pair of 20 kinds) against fpc:
202 differed, now none.

Test: test_nested_routine_reads_enclosing_consts.
