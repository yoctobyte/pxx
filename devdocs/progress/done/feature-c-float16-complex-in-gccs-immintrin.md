---
summary: "gcc 15's <immintrin.h> includes avx512fp16intrin.h, whose _mm512_set1_pch (_Float16 _Complex __A) stops pxx's C front: `_Complex is supported for float, double and long double only` (cparser.inc, the _Complex branch). _Float16 itself has no type in the C front (clexer.inc maps _Float32/_Float64/_Float32x/_Float64x only). llvm's BLAKE3 (blake3.c, blake3_dispatch.c, blake3_portable.c, blake3_neon.c, via blake3_impl.h's #include <immintrin.h>) hits it, so LLVMSupport cannot be built by pxx alone."
type: feature
track: C
prio: 50
status: done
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

## Done 2026-12-23 (claude-dupwt)

With crtl's own headers instead of a _Float16 type. _Float16 was only the
first error: gcc's <immintrin.h> also needs its __builtin_ia32_ functions and
names (`__v2di`) that crtl's <emmintrin.h> does not have.

- <smmintrin.h> (SSE4.1 and 4.2), <nmmintrin.h>, <wmmintrin.h> (AES-NI,
  PCLMULQDQ), <popcntintrin.h>, <immintrin.h> (all of those, SHA, rdrand,
  rdseed) and <x86intrin.h> (rdtsc).
- The inline assembler and the gas front end encode the instructions they
  use, plus tzcnt and lzcnt: 275 operand forms, the same bytes as gas.

Test: c_crtl_sse4_aes_intrinsics, the same as gcc 15 at -O0 and -O2 on a
processor with SSE4.2 and AES (it needs one to run). The SHA intrinsics and
rdseed are not run-tested: no processor here has SHA.

Still open: AVX (`__m256i` is undeclared; __AVX__ is not defined), _Float16
itself (feature-c-float16-type), most float SSE (`_mm_add_ps`).
