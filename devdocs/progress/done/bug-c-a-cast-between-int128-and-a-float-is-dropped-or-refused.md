---
slug: bug-c-a-cast-between-int128-and-a-float-is-dropped-or-refused
track: C
prio: 50
type: bug
status: done
created: 2026-12-24
owner: claude-dupwt
summary: "`(long double)n` of an __int128 was dropped, `(__int128)d` refused"
---

# `(long double)n` of an __int128 was dropped, `(__int128)d` refused

The cast to a floating type kept the integer, so `printf("%Lf", (long double)n)`
printed whatever lay on the stack; the cast from one was refused. Both go
through a temporary now. On x86-64 the long double conversions keep all 64 bits
of the mantissa (they went through a double). aarch64: as its long double, a
double. Test c_int128_to_and_from_floats.
