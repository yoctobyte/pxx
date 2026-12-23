---
summary: "gcc 15's <immintrin.h> includes avx512fp16intrin.h, whose _mm512_set1_pch (_Float16 _Complex __A) stops pxx's C front: `_Complex is supported for float, double and long double only` (cparser.inc, the _Complex branch). _Float16 itself has no type in the C front (clexer.inc maps _Float32/_Float64/_Float32x/_Float64x only). llvm's BLAKE3 (blake3.c, blake3_dispatch.c, blake3_portable.c, blake3_neon.c, via blake3_impl.h's #include <immintrin.h>) hits it, so LLVMSupport cannot be built by pxx alone."
type: feature
track: C
prio: 50
status: open
created: 2026-12-23
found-by: claude-dupwt (llvm ADTTests through pxx)
tags: [cfront, simd, immintrin, llvm]
blocked-by: []
---
# `_Float16 _Complex` in gcc's immintrin.h

## Reproduce

```c
#include <immintrin.h>
int main (void) { return 0; }
```

pxx: `pascal26:7209: error: C: _Complex is supported for float, double and
long double only ...`. Line 7209 is avx512fp16intrin.h's
`_mm512_set1_pch (_Float16 _Complex __A)`. Also note the missing file name
in the message: it gives only the line number in the preprocessed stream.

## Needed

- A `_Float16` type in the C front: 2 bytes, passed in xmm on x86-64 as gcc
  does. Arithmetic goes through float. At least as a layout type, because
  the intrinsic headers only pass it around.
- `_Complex _Float16`: struct __pxx_complex_float16 in pxx/complex_types.h,
  as the other three.

Lane: C vector types and intrinsics (frank).
