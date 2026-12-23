---
prio: 40
type: feature
status: done
track: C
---

# crtl: the float, SSE4 and AES intrinsics are single instructions

The compiler turned only the integer SSE2/SSSE3 calls into instructions on
vectors in registers (cvector.inc CVecIntrinsic). Its table now has the float
and double ones, SSE4.1, AES-NI, PCLMULQDQ, casts and conversions.

Three loops at -O2 on plexus, the same results everywhere (ms, two runs on a
busy machine):

| loop | before | now | gcc 15 |
|---|---|---|---|
| float add, mul, min | 290-306 | 49-72 | 23-30 |
| double sqrt, compare, shuffle | 1273-1362 | 82-88 | 72-77 |
| aesenc, pclmulqdq, pmulld, pblendw | 1016-1032 | 39-44 | 33-38 |

Blends, rounds and the carry-less multiply are functions now, not macros, so
an immediate that is no constant works too
(c_sse_immediates_that_are_not_constant).

Still a call: _mm_set*_ps/_pd of values, scalar results (_mm_cvtss_f32,
_mm_movemask_ps, the comi family), blendv, dp, insert_ps, the string compares.
