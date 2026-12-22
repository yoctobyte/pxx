---
title: "C and C++: GNU vector types (vector_size)"
status: open
area: c-frontend
created: 2026-12-22
---

Using one is an error today (bug-c-vector-size-is-silently-ignored). Needed:
element-wise operators, subscripts, initializers, casts between vectors of one
size, __builtin_shuffle and __builtin_ia32_*. Users: libcpp/lex.cc's SSE line
search and libiberty/sha1.c (tools/nodisx/gcc15 turns both off), and gcc's own
<emmintrin.h> (pxx has its own, with __m128i as a union).
