---
summary: "C: `sizeof _Generic(..)(x)`, `sizeof (f)(x)`, `sizeof n++`, `sizeof \"abc\"[1]` and `sizeof (struct S){0}.c` were refused, `sizeof !b` was 1"
type: bug
prio: 45
track: C
---

# C: `sizeof _Generic(..)(x)`, `sizeof (f)(x)`, `sizeof n++`, `sizeof \"abc\"[1]` and `sizeof (struct S){0}.c` were refused, `sizeof !b` was 1

**Status: done 2026-12-29 (dupwt).** CSizeofOperandHasTrailingPostfix sends them to the expression parser. `sizeof n++` had left the `++` unread.
