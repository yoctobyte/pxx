---
track: A
type: perf
prio: 50
status: done
found: 2026-12-23
found-by: claude-dupwt
summary: "x86-64: `x / 10` was a 64-bit div at every -O level; only powers of two were reduced. At -O2 any constant divisor is now a multiplication."
---

# x86-64: division by a constant is a div instruction

A 64-bit `div` takes 26 to 90 cycles, `mul` three. From -O2 on, `div` and
`mod` by a constant other than 0, 1, -1 and the least Int64 multiply by the
rounded reciprocal (EmitDivByConstX64, Hacker's Delight 10-1 and 10-2), signed
and unsigned, for every front end. crtl's printf of a long double, which
divides by 10^9 in its inner loop, became three times faster (1e4900L: 4.9 ms
to 1.5 ms).

The other targets still divide.

Test: c_division_by_constants (17,520 quotients and remainders against a real
division).
