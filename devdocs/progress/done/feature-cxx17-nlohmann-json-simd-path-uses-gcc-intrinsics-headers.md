---
title: "C++17: nlohmann json's SIMD path reads gcc's intrinsics headers, not crtl's"
status: done
area: cxx17-frontend
created: 2026-12-23
---

nlohmann json (single_include/nlohmann/json.hpp, seven's corpus) includes
<emmintrin.h> on x86-64 unless JSON_NO_SIMD is defined: its string scanner
(line 12792) and its double-to-text conversion (line 36576, ported from
Zmij). With the C++17 row's flags, -I/usr/lib/gcc/x86_64-linux-gnu/15/include
is on the path, so that is gcc's header, and pxx stops in gcc's
xmmintrin.h:1062 (_mm_move_ss: `__builtin_shuffle` over a
`(__attribute__((__vector_size__ (16))) int) {4,1,2,3}` compound literal):
"expected `)` (at `int`)".

gcc's intrinsics are written over GNU vector types (frank-user has
feature-c-gnu-vector-types) AND __builtin_ia32_* calls, one per SSE
instruction. crtl has its own <emmintrin.h>, <xmmintrin.h>, <tmmintrin.h>
with __m128i as a union. Of the 38 intrinsics json.hpp names, crtl lacks only
_mm_setr_epi8.

Options (frank-user, 2026-12-23): put crtl's intrinsics headers ahead of
gcc's on the C++ include path, plus _mm_setr_epi8; or implement the
__builtin_ia32_* that gcc's headers call. The first is smaller and also
helps every other x86 SIMD user (feature-c-x86-simd-intrinsics-for-pixman).

Until then json builds with -DJSON_NO_SIMD, its own portable path.

Done 2026-12-24: crtl intrinsics headers ahead of gcc (cpreproc), __pxx_vector_size__ in C++, asm `::`. json SIMD output matches g++.
