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

## Scalar arguments and results (2026-12-23)

The ones that took or gave a scalar stayed calls. `_mm_set*`, `_mm_load_ss` and
the like, `_mm_cvtss_f32`, `_mm_cvtsi128_si32`, movemask, extract, insert, comi /
ucomi, ptest, `_mm_store_ss`, cvtsi32_ss and blendv are now built from single
instructions in place (cvector.inc `Several`; VEC_OP_TOINT for a result in a
general register). 2 to 16 times faster in a loop; 2.3 to 8.4 times gcc's time.
Still calls: dp, insert_ps, string compares, crc32, popcnt.

Test: test/c_sse_scalar_intrinsics_inline.c, the same as gcc at -O0, -O2, -O3.
