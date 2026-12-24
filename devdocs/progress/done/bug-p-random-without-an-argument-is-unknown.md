---
summary: "x := Random (the 0..1 form) was an undefined variable"
type: bug
prio: 60
track: P
---

# x := Random (the 0..1 form) was an undefined variable

**Status: fixed 2026-12-24 (dupwt).** builtin.pas had only Random(range). The bare name now pulls the unit when it
is used as an operand.

Test: test_random_without_argument.
