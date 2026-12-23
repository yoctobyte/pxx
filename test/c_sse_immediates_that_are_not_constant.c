#include <smmintrin.h>
#include <wmmintrin.h>
#include <stdio.h>
#ifdef __PXX__
#define S(T, f, n) f (a, b, n)
#endif
int main (void)
{
  int i, bad = 0; __m128i a = _mm_set_epi64x (0x8123456789abcdefll, 0xfedcba9876543210ll), b = _mm_set_epi64x (0x0f1e2d3c4b5a6978ll, 0x99887766554433ffll), r, s;
  volatile int v;
#define K(f, n) v = n; r = f (a, b, v); s = f (a, b, n); for (i = 0; i < 2; i++) bad += ((long long *) &r)[i] != ((long long *) &s)[i];
  K (_mm_clmulepi64_si128, 0) K (_mm_clmulepi64_si128, 1) K (_mm_clmulepi64_si128, 0x10) K (_mm_clmulepi64_si128, 0x11)
  K (_mm_blend_epi16, 0x5a) K (_mm_blend_epi16, 0xff) K (_mm_blend_epi16, 1)
  { __m128 f = _mm_setr_ps (1.5f, -1.5f, 2.5f, -0.2f), g, h; int m;
#define J(n) v = n; g = _mm_round_ps (f, v); h = _mm_round_ps (f, n); bad += _mm_movemask_ps (_mm_cmpneq_ps (g, h));
    J (0) J (1) J (2) J (3) J (4) J (8) J (9) J (10) J (11) (void) m; }
  printf ("non-constant immediates: %d wrong\n", bad); return 0;
}
