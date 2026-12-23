/* SSE2/SSSE3 intrinsics as single instructions with their values kept in
   registers, among stores through pointers, branches, loops and calls;
   made at random, the output is gcc's */
#include <tmmintrin.h>
#include <stdio.h>
#include <string.h>
static __m128i g0, g1, g2; static unsigned char buf[80];
static __m128i help (__m128i a, __m128i b) { __m128i t = _mm_add_epi16 (a, b); g2 = _mm_add_epi32 (g2, t); return _mm_sub_epi32 (t, _mm_srli_epi32 (b, 3)); }
static void show (const char *s, __m128i v) { unsigned long long q[2]; _mm_storeu_si128 ((__m128i *) q, v); printf ("%s %016llx%016llx\n", s, q[1], q[0]); }
static int f0 (__m128i pv, int n)
{
  __m128i v0 = pv, v1 = _mm_slli_epi16 (pv, 3), v2 = _mm_loadu_si128 ((__m128i *) buf), v3 = g1, v4 = _mm_setzero_si128 (), a[3], *p = &v1; double f = 1.25; int i1, i2, i3, i4;
  a[0] = v1; a[1] = v2; a[2] = pv;
  v2 = _mm_add_epi64 (g0, g1);
  g0 = v1;
  v1 = g0;
  g1 = v3;
  p = &g1;
  for (i1 = 0; i1 < 3; i1++) {
    _mm_store_si128 (p, v3);
    v2 = _mm_sub_epi16 (_mm_unpackhi_epi16 (_mm_shuffle_epi8 (v1, pv), v1), _mm_adds_epi8 (_mm_cmpeq_epi8 (pv, a[0]), _mm_packs_epi32 (v3, v3)));
    v4 = _mm_hadd_epi32 (_mm_packs_epi16 (_mm_adds_epi8 (a[1], a[0]), a[2]), _mm_cmpgt_epi8 (g0, _mm_hadd_epi32 (a[0], g1)));
  }
  a[2] = v1;
  for (i1 = 0; i1 < 3; i1++) {
    ((int *) &v0)[n & 1] ^= n;
    f = f * 1.5 + n; n += f > 100.0 ? 3 : 1; if (f > 1000.0) f = 1.25;
  }
  g1 = help (_mm_abs_epi16 (_mm_slli_epi16 (a[2], 8)), v1);
  v3 = _mm_shuffle_epi32 (_mm_slli_epi32 (_mm_hadd_epi16 (v2, g0), 7), 70);
  if (n & 4) {
    a[0] = _mm_slli_epi32 (_mm_load_si128 (p), 3);
    v2 = v3;
    g1 = v4;
  } else {
    a[0] = _mm_madd_epi16 (_mm_load_si128 (p), _mm_srli_si128 (_mm_load_si128 (p), 33));
    ((int *) &a[2])[n & 1] ^= n;
  }
  if (n & 8) {
    v1 = _mm_max_epu8 (v1, help (_mm_adds_epu16 (v0, g1), v1));
    for (i2 = 0; i2 < 3; i2++) {
      v3 = _mm_sub_epi16 (_mm_avg_epu8 (_mm_packus_epi16 (a[2], a[2]), _mm_mul_epu32 (v1, v4)), _mm_cmpgt_epi32 (v0, g0));
      g0 = _mm_cvtsi64_si128 (n * 0x123456789LL);
      for (i3 = 0; i3 < 3; i3++) {
        v4 = _mm_sub_epi32 (_mm_subs_epu8 (_mm_andnot_si128 (pv, v3), _mm_shufflelo_epi16 (v3, 102)), _mm_avg_epu8 (_mm_srli_epi16 (a[2], 7), g1));
      }
    }
  }
  show ("v0", v0);
  show ("v1", v1);
  show ("v2", v2);
  show ("v3", v3);
  show ("v4", v4);
  show ("a[0]", a[0]);
  show ("a[1]", a[1]);
  show ("a[2]", a[2]);
  show ("g0", g0);
  show ("g1", g1);
  show ("pv", pv);
  show ("*p", *p);
  printf ("%d %g\n", n, f); return n;
}
static int f1 (__m128i pv, int n)
{
  __m128i v0 = pv, v1 = _mm_slli_epi16 (pv, 3), v2 = _mm_loadu_si128 ((__m128i *) buf), v3 = g1, v4 = _mm_setzero_si128 (), a[3], *p = &v1; double f = 1.25; int i1, i2, i3, i4;
  a[0] = v1; a[1] = v2; a[2] = pv;
  a[0] = _mm_load_si128 (p);
  v3 = a[2];
  v3 = _mm_cmpeq_epi8 (_mm_abs_epi16 (_mm_cvtsi64_si128 (n * 0x123456789LL)), _mm_shuffle_epi32 (_mm_abs_epi8 (v3), 244));
  if (n & 8) {
    a[1] = _mm_cmplt_epi32 (_mm_loadu_si128 ((const __m128i *) (buf + (n & 31))), _mm_srli_epi64 (help (g1, pv), 3));
    _mm_store_si128 (p, _mm_packus_epi16 (_mm_slli_epi16 (g0, 3), pv));
    v2 = _mm_hadd_epi16 (v3, v3);
  } else {
    g1 = _mm_unpacklo_epi64 (_mm_sub_epi8 (a[0], _mm_cvtsi32_si128 ((int) f)), _mm_abs_epi32 (v2));
    _mm_storeu_si128 ((__m128i *) (buf + (n & 47)), a[2]);
  }
  n = n * 5 + _mm_movemask_epi8 (_mm_andnot_si128 (v2, g1));
  f = f * 1.5 + n; n += f > 100.0 ? 3 : 1; if (f > 1000.0) f = 1.25;
  _mm_storeu_si128 ((__m128i *) (buf + (n & 47)), _mm_unpacklo_epi32 (_mm_packus_epi16 (v1, v0), v4));
  v1 = _mm_unpackhi_epi8 (v1, _mm_cmpeq_epi8 (help (v3, a[2]), _mm_xor_si128 (v3, v4)));
  v3 = (n & 1) ? _mm_abs_epi8 (_mm_max_epu8 (v1, a[1])) : pv;
  v1 = _mm_cvtsi32_si128 (n);
  pv = (n & 1) ? _mm_srli_epi64 (_mm_sub_epi8 (v3, v1), 12) : _mm_alignr_epi8 (pv, _mm_abs_epi8 (g0), 12);
  v3 = _mm_adds_epi16 (_mm_srli_epi16 (_mm_packs_epi32 (v0, g0), 31), _mm_adds_epi8 (v3, help (v4, v2)));
  show ("v0", v0);
  show ("v1", v1);
  show ("v2", v2);
  show ("v3", v3);
  show ("v4", v4);
  show ("a[0]", a[0]);
  show ("a[1]", a[1]);
  show ("a[2]", a[2]);
  show ("g0", g0);
  show ("g1", g1);
  show ("pv", pv);
  show ("*p", *p);
  printf ("%d %g\n", n, f); return n;
}
static int f2 (__m128i pv, int n)
{
  __m128i v0 = pv, v1 = _mm_slli_epi16 (pv, 3), v2 = _mm_loadu_si128 ((__m128i *) buf), v3 = g1, v4 = _mm_setzero_si128 (), a[3], *p = &v1; double f = 1.25; int i1, i2, i3, i4;
  a[0] = v1; a[1] = v2; a[2] = pv;
  v2 = _mm_shufflehi_epi16 (_mm_shufflelo_epi16 (_mm_unpacklo_epi64 (g1, a[0]), 45), 142);
  v2 = _mm_adds_epi8 (_mm_add_epi16 (_mm_xor_si128 (g1, v1), _mm_adds_epu16 (a[0], a[1])), _mm_loadu_si128 ((const __m128i *) (buf + (n & 31))));
  v2 = v3;
  v2 = (n & 1) ? _mm_sub_epi64 (v4, _mm_unpacklo_epi32 (v4, pv)) : a[0];
  if (n & 4) {
    g0 = _mm_subs_epi8 (_mm_subs_epu16 (_mm_loadu_si128 ((const __m128i *) (buf + (n & 31))), pv), _mm_unpacklo_epi8 (_mm_hadd_epi32 (g0, v3), help (pv, a[0])));
  }
  if (n & 1) {
    p = &v4;
  } else {
    pv = _mm_abs_epi32 (_mm_srai_epi32 (_mm_cmpgt_epi32 (a[2], v4), 15));
    a[0] = _mm_load_si128 (p);
  }
  for (i1 = 0; i1 < 3; i1++) {
    v0 = _mm_load_si128 (p);
    a[0] = a[0];
    a[2] = _mm_cmpeq_epi32 (g0, _mm_shuffle_epi32 (_mm_adds_epi16 (g1, v0), 153));
  }
  v3 = g0;
  if (n & 2) {
    if (n & 8) {
      f = f * 1.5 + n; n += f > 100.0 ? 3 : 1; if (f > 1000.0) f = 1.25;
      v4 = _mm_srli_epi64 (g0, 33);
    } else {
      ((short *) &g0)[n & 1] ^= n;
      f = f * 1.5 + n; n += f > 100.0 ? 3 : 1; if (f > 1000.0) f = 1.25;
    }
    _mm_store_si128 (p, _mm_shuffle_epi32 (_mm_abs_epi32 (pv), 117));
    v0 = a[0];
  }
  a[2] = _mm_cmpeq_epi16 (g0, _mm_slli_epi64 (_mm_packs_epi32 (g0, v1), 33));
  _mm_storeu_si128 ((__m128i *) (buf + (n & 47)), _mm_slli_epi64 (_mm_adds_epi8 (v3, v3), 4));
  f = f * 1.5 + n; n += f > 100.0 ? 3 : 1; if (f > 1000.0) f = 1.25;
  show ("v0", v0);
  show ("v1", v1);
  show ("v2", v2);
  show ("v3", v3);
  show ("v4", v4);
  show ("a[0]", a[0]);
  show ("a[1]", a[1]);
  show ("a[2]", a[2]);
  show ("g0", g0);
  show ("g1", g1);
  show ("pv", pv);
  show ("*p", *p);
  printf ("%d %g\n", n, f); return n;
}
static int f3 (__m128i pv, int n)
{
  __m128i v0 = pv, v1 = _mm_slli_epi16 (pv, 3), v2 = _mm_loadu_si128 ((__m128i *) buf), v3 = g1, v4 = _mm_setzero_si128 (), a[3], *p = &v1; double f = 1.25; int i1, i2, i3, i4;
  a[0] = v1; a[1] = v2; a[2] = pv;
  for (i1 = 0; i1 < 3; i1++) {
    if (n & 1) {
      v4 = (n & 1) ? _mm_shufflehi_epi16 (_mm_subs_epi8 (v2, pv), 155) : _mm_sub_epi8 (v0, _mm_cmpgt_epi16 (v3, v4));
      ((char *) &a[2])[n & 1] ^= n;
    } else {
      n = n * 5 + _mm_movemask_epi8 (help (v4, a[2]));
      a[2] = g0;
    }
    for (i2 = 0; i2 < 3; i2++) {
      for (i3 = 0; i3 < 3; i3++) {
        v3 = v1;
        g0 = _mm_avg_epu16 (pv, _mm_hadd_epi32 (a[0], a[2]));
      }
      v2 = a[2];
    }
  }
  ((long long *) &v4)[n & 1] ^= n;
  f = f * 1.5 + n; n += f > 100.0 ? 3 : 1; if (f > 1000.0) f = 1.25;
  a[1] = _mm_maddubs_epi16 (_mm_madd_epi16 (_mm_shufflelo_epi16 (v3, 6), _mm_cvtsi64_si128 (n * 0x123456789LL)), _mm_adds_epi8 (_mm_hadd_epi16 (a[0], v4), _mm_abs_epi16 (pv)));
  v2 = v4;
  a[0] = a[0];
  n = n * 5 + _mm_movemask_epi8 (_mm_add_epi16 (pv, g0));
  _mm_storeu_si128 ((__m128i *) (buf + (n & 47)), _mm_srli_epi16 (_mm_loadu_si128 ((const __m128i *) (buf + (n & 31))), 12));
  v2 = _mm_mulhi_epu16 (_mm_unpackhi_epi8 (a[2], _mm_mulhi_epu16 (pv, pv)), a[2]);
  _mm_storeu_si128 ((__m128i *) (buf + (n & 47)), _mm_sub_epi32 (_mm_adds_epi8 (a[2], a[2]), _mm_cvtsi32_si128 ((int) f)));
  g0 = v1;
  g0 = v3;
  show ("v0", v0);
  show ("v1", v1);
  show ("v2", v2);
  show ("v3", v3);
  show ("v4", v4);
  show ("a[0]", a[0]);
  show ("a[1]", a[1]);
  show ("a[2]", a[2]);
  show ("g0", g0);
  show ("g1", g1);
  show ("pv", pv);
  show ("*p", *p);
  printf ("%d %g\n", n, f); return n;
}
int main (void)
{
  int i, k, n = 7;
  for (i = 0; i < 80; i++) buf[i] = i * 37 + 11;
  g0 = _mm_loadu_si128 ((__m128i *) (buf + 5)); g1 = _mm_loadu_si128 ((__m128i *) (buf + 21));
  for (k = 0; k < 3; k++) {
    n = f0 (_mm_loadu_si128 ((__m128i *) (buf + k * 7)), n + k);
    n = f1 (_mm_loadu_si128 ((__m128i *) (buf + k * 7)), n + k);
    n = f2 (_mm_loadu_si128 ((__m128i *) (buf + k * 7)), n + k);
    n = f3 (_mm_loadu_si128 ((__m128i *) (buf + k * 7)), n + k);
  }
  show ("g2", g2); return 0;
}
