---
title: "C and C++: GNU vector types (vector_size)"
status: open
priority: 45
area: c-frontend
created: 2026-12-22
---

## Done 2026-12-23: C

`typedef int v4si __attribute__ ((vector_size (16)))` is a type of its own
(compiler/cvector.inc): a record of one array, N bytes, N-aligned. Supported:

- `+ - * / % & | ^ << >>`, unary `- ~ +`, `++ --`, compound assignment, a
  scalar operand on either side, comparisons (0 / -1 elements);
- subscripts, initializers, compound literals, members, arrays, pointers;
- casts between vectors of one size and to and from an integer of that size;
- `__builtin_shuffle`, `__builtin_shufflevector`, `__builtin_convertvector`;
- the size as an expression, `sizeof (T) * 4` with T a typedef included.

Operators are lowered element by element (a loop above 8 elements), no SIMD
instructions. Rows c_vecop26, c_vecprog26 (ChaCha20, a matrix product, a
byte search), c_vecerr26.

## Open

- C++: still an error when used. A user: nlohmann json includes gcc's
  <emmintrin.h> (xmmintrin.h:1062, _mm_move_ss) unless JSON_NO_SIMD.
- Calls between pxx and gcc objects: gcc passes a vector of 8 or 16 bytes in
  an SSE register, pxx passes the record in integer registers. Within pxx
  objects calls agree. pxx's own __m128i (emmintrin.h) has the same gap.
- `__builtin_ia32_*`: libcpp/lex.cc's SSE line search (tools/nodisx/gcc15
  turns it off).
- `int x[3] __attribute__ ((vector_size (16)))`: an error, use a typedef.
- `_Alignof` of a 32-byte vector is 16 in gcc (without -mavx), 32 in pxx;
  the layout, `__alignof__` and offsets agree.
- vector_size in a system header is still ignored, as before.
- test/c_vector_size_use_refused.c and c_vector_size_declaration_refused.c
  asserted the old error; no row runs them any more, they can be deleted.
