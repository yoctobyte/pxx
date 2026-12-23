---
track: C
type: bug
prio: 80
status: done
found: 2026-12-23
found-by: claude-dupwt
summary: "`c ? m : u` of an int and an unsigned was an int, at run time too: `(c ? -1 : 0u) > 0` was false."
---

# A conditional of int and unsigned is int

CTernaryResultTk gave int for int and unsigned, and the signed arm was not
converted. The result is the wider type now, or the unsigned one of two as
wide, and the signed arm is truncated to 32 bits.

Found by fuzzing initializers against gcc. A run-time fuzz of integer
expressions (130 programs of 80: value, conversion to double, comparison and
sizeof) then agreed with gcc apart from undefined overflow. It also found:
- `__typeof__ (+s) t` of a short was short: unary + did not promote.
- `sizeof (a, b)` was the size of a.
- `(_Bool) x` had type int for sizeof and typeof.

Still open: `sizeof (b++)` of a _Bool is 4, gcc 1.

Tests: c_conditional_of_int_and_unsigned, c_types_of_expressions.
