#include "c_vector_abi_m128i.h"
__m128i g1 (__m128i a, __m128i b) { return _mm_add_epi32 (a, _mm_unpacklo_epi8 (b, a)); }
__m128i g2 (int k, __m128i a) { return _mm_xor_si128 (_mm_set1_epi8 (k), _mm_srli_epi16 (a, 3)) ; }
__m128d g3 (__m128d a) { return a + a; }
int g4 (__m64 m, __m128 f) { union { __m64 m; int i[2]; } u; u.m = m; return u.i[1] + (int) f[2]; }
