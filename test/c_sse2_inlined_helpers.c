/* static helpers on vectors, inlined at -O2: by value, through pointers
   (two of them possibly the same object), void, and calling each other;
   made at random, the output is gcc's */
#include <tmmintrin.h>
#include <stdio.h>
#include <string.h>
static __m128i g0, g1, g2; static unsigned char buf[80];
static __m128i help (__m128i a, __m128i b) { __m128i t = _mm_add_epi16 (a, b); g2 = _mm_add_epi32 (g2, t); return _mm_sub_epi32 (t, _mm_srli_epi32 (b, 3)); }
static void show (const char *s, __m128i v) { unsigned long long q[2]; _mm_storeu_si128 ((__m128i *) q, v); printf ("%s %016llx%016llx\n", s, q[1], q[0]); }
static __inline__ __m128i hv0 (__m128i x, __m128i y, int n)
{
  __m128i t = help (_mm_cmplt_epi16 (x, x), _mm_slli_epi64 (x, 15)), u = x;
  g2 = _mm_add_epi32 (g2, t);
  return _mm_load_si128 (&u);
}
static void hp0 (__m128i x, __m128i *o, __m128i *q, int n)
{
  __m128i t = _mm_srai_epi32 (*o, 64);
  *o = _mm_shufflehi_epi16 (*q, 103);
  *o = _mm_loadu_si128 ((const __m128i *) (buf + (n & 31)));
  t = _mm_abs_epi8 (_mm_shufflelo_epi16 (*q, 21));
  t = hv0 (_mm_cvtsi64_si128 (n * 0x123456789LL), x, 5);
}
static __inline__ __m128i hv1 (__m128i x, __m128i y, int n)
{
  __m128i t = help (_mm_cmplt_epi8 (x, y), _mm_mullo_epi16 (x, x)), u = _mm_add_epi8 (_mm_cmpeq_epi8 (y, x), _mm_packus_epi16 (x, x));
  t = _mm_srli_si128 (u, 7);
  u = _mm_cvtsi64_si128 (n * 0x123456789LL);
  return _mm_cmpeq_epi16 (_mm_alignr_epi8 (t, x, 0), _mm_cmplt_epi16 (u, t));
}
static void hp1 (__m128i x, __m128i *o, __m128i *q, int n)
{
  __m128i t = _mm_unpacklo_epi64 (_mm_unpacklo_epi32 (*q, *o), *o);
  x = x;
  *q = t;
  t = _mm_alignr_epi8 (x, hv0 (x, *q, n & 3), 7);
  *q = _mm_or_si128 (_mm_andnot_si128 (*o, t), _mm_slli_epi16 (*q, 33));
}
static __inline__ __m128i hv2 (__m128i x, __m128i y, int n)
{
  __m128i t = _mm_slli_epi64 (_mm_add_epi64 (y, x), 16), u = hv0 (_mm_min_epu8 (x, y), _mm_shufflelo_epi16 (y, 165), n & 3);
  x = _mm_mul_epu32 (_mm_slli_epi64 (t, 15), _mm_srli_epi16 (u, 3));
  u = t;
  return _mm_abs_epi32 (_mm_slli_epi32 (t, 1));
}
static void hp2 (__m128i x, __m128i *o, __m128i *q, int n)
{
  __m128i t = _mm_srli_si128 (hv0 (*q, *o, n), 8);
  x = _mm_alignr_epi8 (_mm_shufflehi_epi16 (t, 154), _mm_cmplt_epi8 (*o, t), 10);
  x = _mm_shuffle_epi32 (_mm_cmpgt_epi8 (*q, *q), 87);
  *q = x;
}
static __inline__ __m128i hv3 (__m128i x, __m128i y, int n)
{
  __m128i t = _mm_or_si128 (_mm_adds_epi16 (x, x), _mm_sub_epi64 (y, x)), u = y;
  y = u;
  return hv0 (hv1 (x, t, n), _mm_xor_si128 (y, x), 5);
}
static void hp3 (__m128i x, __m128i *o, __m128i *q, int n)
{
  __m128i t = x;
  *o = _mm_load_si128 (o);
  x = t;
  *q = *q;
  n += 2; t = _mm_cvtsi32_si128 (n); *q = _mm_add_epi32 (*q, t);
}
static int f0 (__m128i pv, int n)
{
  __m128i v0 = pv, v1 = _mm_slli_epi16 (pv, 3), v2 = _mm_loadu_si128 ((__m128i *) buf), v3 = g1, v4 = _mm_setzero_si128 (), a[3], *p = &v1; double f = 1.25; int i1, i2, i3, i4;
  a[0] = v1; a[1] = v2; a[2] = pv;
  _mm_store_si128 (p, _mm_shuffle_epi32 (_mm_abs_epi16 (a[1]), 250));
  g0 = (n & 1) ? hv3 (_mm_shufflelo_epi16 (v0, 147), _mm_alignr_epi8 (v2, a[1], 12), n & 3) : _mm_shuffle_epi32 (a[2], 162);
  hp3 (_mm_cvtsi64_si128 (n * 0x123456789LL), &v0, &g1, 3);
  a[1] = (n & 1) ? _mm_sub_epi32 (hv2 (g1, g0, n & 3), v2) : _mm_loadu_si128 ((const __m128i *) (buf + (n & 31)));
  p = &a[0];
  for (i1 = 0; i1 < 3; i1++) {
    a[1] = _mm_cmpgt_epi16 (hv2 (_mm_load_si128 (p), g1, n), a[1]);
  }
  pv = _mm_and_si128 (hv2 (_mm_add_epi64 (g0, v0), pv, 5), _mm_cmpgt_epi8 (_mm_srli_si128 (v1, 7), _mm_shufflehi_epi16 (a[0], 235)));
  hp3 (_mm_load_si128 (p), &v4, &a[2], n + 1);
  a[2] = _mm_shuffle_epi8 (_mm_srli_epi64 (_mm_abs_epi8 (a[1]), 1), _mm_alignr_epi8 (_mm_cmpeq_epi16 (g1, v2), _mm_alignr_epi8 (v2, v2, 15), 15));
  v1 = (n & 1) ? _mm_avg_epu16 (_mm_slli_epi32 (g1, 0), a[0]) : hv3 (g0, a[0], n & 3);
  hp2 (_mm_packus_epi16 (a[1], pv), &v3, &v2, n);
  v4 = g1;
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
  for (i1 = 0; i1 < 3; i1++) {
    v1 = _mm_packs_epi16 (g1, v4);
    hp1 (_mm_cmpeq_epi32 (v3, a[1]), &g0, &v4, 3);
  }
  p = &v0;
  _mm_store_si128 (p, v4);
  for (i1 = 0; i1 < 3; i1++) {
    hp1 (_mm_cmplt_epi16 (g0, a[2]), &g1, &v3, 3);
    hp1 (_mm_shufflehi_epi16 (g0, 130), &pv, &a[0], n + 1);
    if (n & 4) {
      v4 = pv;
      v2 = _mm_packs_epi16 (_mm_srai_epi16 (_mm_hadd_epi32 (v2, pv), 0), _mm_srli_si128 (_mm_shuffle_epi32 (v3, 88), 31));
    }
  }
  hp3 (g1, &v3, &pv, n + 1);
  hp0 (_mm_subs_epu8 (g0, g0), &a[1], &v0, n);
  ((char *) &v1)[n & 1] ^= n;
  if (n & 4) {
    hp2 (hv0 (v2, v0, n), &a[0], &v0, n);
    hp0 (_mm_srai_epi16 (v1, 1), &v0, &a[1], n + 1);
  } else {
    pv = a[1];
    _mm_store_si128 (p, _mm_abs_epi32 (hv2 (v3, a[1], n)));
  }
  if (n & 8) {
    ((short *) &g0)[n & 1] ^= n;
    v4 = _mm_unpacklo_epi64 (hv3 (hv1 (a[2], g0, n), _mm_cmpeq_epi32 (v3, v0), n & 3), _mm_shuffle_epi32 (v1, 185));
    v0 = _mm_alignr_epi8 (_mm_srai_epi32 (_mm_subs_epi8 (v0, v3), 33), g1, 1);
  } else {
    v1 = _mm_slli_epi16 (a[2], 64);
    v1 = v2;
  }
  v2 = _mm_add_epi8 (pv, v0);
  _mm_storeu_si128 ((__m128i *) (buf + (n & 47)), _mm_cvtsi32_si128 ((int) f));
  n = n * 5 + _mm_movemask_epi8 (_mm_hadd_epi16 (v0, a[1]));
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
  v4 = hv1 (hv2 (_mm_unpacklo_epi8 (g1, v2), hv0 (g1, v0, n), n & 3), _mm_hadd_epi32 (help (g1, a[0]), _mm_srli_si128 (v1, 64)), n & 3);
  a[0] = _mm_abs_epi8 (_mm_slli_epi32 (_mm_adds_epi16 (v3, a[0]), 33));
  if (n & 4) {
    g1 = _mm_adds_epu8 (_mm_unpacklo_epi8 (_mm_slli_epi16 (v2, 1), v4), _mm_srli_epi16 (_mm_unpackhi_epi16 (pv, v4), 31));
    a[1] = _mm_alignr_epi8 (_mm_alignr_epi8 (g0, _mm_cmpeq_epi32 (v4, pv), 5), g0, 12);
    hp2 (v2, &v3, &a[0], 3);
  }
  a[0] = a[2];
  a[1] = _mm_slli_epi32 (_mm_shufflelo_epi16 (_mm_cvtsi32_si128 ((int) f), 195), 33);
  v4 = _mm_cmpeq_epi16 (_mm_andnot_si128 (_mm_unpackhi_epi8 (g1, v4), _mm_xor_si128 (a[0], v2)), v4);
  hp2 (a[2], &a[2], &v4, n);
  ((char *) &a[2])[n & 1] ^= n;
  n = n * 5 + _mm_movemask_epi8 (_mm_shufflehi_epi16 (g1, 139));
  hp0 (pv, &g0, &g0, n);
  v2 = v4;
  hp1 (_mm_sub_epi16 (g0, g1), &v4, &a[1], n);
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
  v3 = _mm_alignr_epi8 (_mm_sad_epu8 (_mm_srai_epi32 (v2, 8), _mm_unpackhi_epi32 (v2, v1)), _mm_srai_epi32 (_mm_avg_epu16 (v0, a[0]), 16), 8);
  pv = _mm_unpackhi_epi32 (_mm_mulhi_epu16 (v2, _mm_adds_epu8 (pv, g0)), _mm_add_epi64 (hv3 (v3, g0, n), _mm_abs_epi16 (pv)));
  for (i1 = 0; i1 < 3; i1++) {
    v2 = a[2];
    hp3 (a[1], &a[2], &v1, n + 1);
    g1 = _mm_max_epu8 (_mm_add_epi64 (_mm_cmpgt_epi8 (g0, v1), _mm_srai_epi32 (pv, 16)), _mm_alignr_epi8 (_mm_subs_epu16 (a[0], a[2]), _mm_alignr_epi8 (a[2], a[1], 10), 10));
  }
  _mm_store_si128 (p, _mm_andnot_si128 (_mm_mulhrs_epi16 (a[2], v2), a[1]));
  v0 = _mm_cmpeq_epi8 (help (_mm_abs_epi16 (v0), a[0]), v0);
  ((long long *) &v4)[n & 1] ^= n;
  hp1 (_mm_and_si128 (v3, a[0]), &v4, &v2, n + 1);
  v3 = v4;
  v0 = _mm_mullo_epi16 (v3, v4);
  v1 = _mm_cmpgt_epi8 (_mm_max_epu8 (v2, v3), _mm_srai_epi32 (hv1 (a[2], a[2], n), 0));
  ((long long *) &v0)[n & 1] ^= n;
  v4 = _mm_srli_epi64 (_mm_srli_si128 (hv2 (g0, v0, n), 1), 31);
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
