/* intrinsics that take or give a scalar, or build a vector from scalars */
#include <smmintrin.h>
#include <stdio.h>
#include <string.h>

static int calls;
static int next (void) { return ++calls; }
static float nan_f (void) { volatile float z = 0; return z / z; }
static float fa[4] = { 1.5f, -2.25f, 3.0f, 4.0f };
static double da[2] = { -1.5, 2.5 };

static void pv (const char *n, __m128i v)
{ unsigned long long w[2]; memcpy (w, &v, 16); printf ("%s %016llx %016llx\n", n, w[1], w[0]); }
static void pf (const char *n, __m128 v) { pv (n, _mm_castps_si128 (v)); }
static void pd (const char *n, __m128d v) { pv (n, _mm_castpd_si128 (v)); }

#define CMPS(a, b) \
  printf ("%d%d%d%d%d%d ", _mm_comieq_ss (a, b), _mm_comilt_ss (a, b), _mm_comile_ss (a, b), \
          _mm_comigt_ss (a, b), _mm_comige_ss (a, b), _mm_comineq_ss (a, b)); \
  printf ("%d%d%d%d%d%d\n", _mm_ucomieq_ss (a, b), _mm_ucomilt_ss (a, b), _mm_ucomile_ss (a, b), \
          _mm_ucomigt_ss (a, b), _mm_ucomige_ss (a, b), _mm_ucomineq_ss (a, b))
#define CMPD(a, b) \
  printf ("%d%d%d%d%d%d ", _mm_comieq_sd (a, b), _mm_comilt_sd (a, b), _mm_comile_sd (a, b), \
          _mm_comigt_sd (a, b), _mm_comige_sd (a, b), _mm_comineq_sd (a, b)); \
  printf ("%d%d%d%d%d%d\n", _mm_ucomieq_sd (a, b), _mm_ucomilt_sd (a, b), _mm_ucomile_sd (a, b), \
          _mm_ucomigt_sd (a, b), _mm_ucomige_sd (a, b), _mm_ucomineq_sd (a, b))

static void work (int i, long long l, float f, double g, unsigned char c, short h)
{
  __m128 v, u; __m128d d, e; __m128i q, r; float fo[4] = { 9, 9, 9, 9 }; double go[2] = { 9, 9 };
  long long lo[2] = { 7, 7 }; int k;

  pf ("set_ss", _mm_set_ss (f)); pf ("set_ss int", _mm_set_ss (i)); pf ("set_ss dbl", _mm_set_ss (g));
  pd ("set_sd", _mm_set_sd (g)); pd ("set_sd int", _mm_set_sd (l)); pd ("set_sd flt", _mm_set_sd (f));
  pf ("set1_ps", _mm_set1_ps (f)); pf ("set1_ps chr", _mm_set1_ps (c)); pf ("set_ps1", _mm_set_ps1 (f));
  pd ("set1_pd", _mm_set1_pd (g)); pd ("set1_pd shr", _mm_set1_pd (h));
  pv ("set1_epi32", _mm_set1_epi32 (i)); pv ("set1_epi32 ll", _mm_set1_epi32 (l)); pv ("set1_epi32 dbl", _mm_set1_epi32 (g));
  pv ("set1_epi16", _mm_set1_epi16 (h)); pv ("set1_epi16 int", _mm_set1_epi16 (i));
  pv ("set1_epi8", _mm_set1_epi8 (c)); pv ("set1_epi8 int", _mm_set1_epi8 (i));
  pv ("set1_epi64x", _mm_set1_epi64x (l)); pv ("set1_epi64x int", _mm_set1_epi64x (i)); pv ("set1_epi64x uns", _mm_set1_epi64x ((unsigned) i));
  pf ("set_ps", _mm_set_ps (f, i, g, c)); pf ("setr_ps", _mm_setr_ps (f, i, g, c));
  pd ("set_pd", _mm_set_pd (g, i)); pd ("setr_pd", _mm_setr_pd (g, f));
  pv ("set_epi32", _mm_set_epi32 (i, c, h, l)); pv ("setr_epi32", _mm_setr_epi32 (i, c, h, l));
  pv ("set_epi64x", _mm_set_epi64x (l, i)); pv ("set_epi64x h", _mm_set_epi64x (h, c));
  pf ("load_ss", _mm_load_ss (fa + 1)); pd ("load_sd", _mm_load_sd (da + 1));
  pf ("load1_ps", _mm_load1_ps (fa + 1)); pf ("load_ps1", _mm_load_ps1 (fa + 2)); pd ("load1_pd", _mm_load1_pd (da));
  pv ("loadl_epi64", _mm_loadl_epi64 ((const __m128i *) da)); pv ("loadu_si64", _mm_loadu_si64 (da + 1));
  pf ("load array", _mm_load1_ps (fa));

  v = _mm_setr_ps (f, -2.75f, 1e10f, -0.0f); u = _mm_setr_ps (2.5f, nan_f (), 3, 4);
  d = _mm_setr_pd (g, -3.5); e = _mm_setr_pd (2.5, 1e30);
  q = _mm_setr_epi32 (i, -2, 0x7fffffff, (int) 0x80000001); r = _mm_set1_epi8 (c);
  printf ("%g %g %g\n", _mm_cvtss_f32 (v), _mm_cvtsd_f64 (d), _mm_cvtss_f32 (_mm_movehl_ps (v, v)));
  printf ("%d %lld %d %lld\n", _mm_cvtsi128_si32 (q), (long long) _mm_cvtsi128_si64 (q), _mm_cvtsi128_si32 (_mm_srli_si128 (q, 4)),
          (long long) _mm_cvtsi128_si64x (q) >> 3);
  printf ("%d %d %d %lld %lld\n", _mm_cvtss_si32 (v), _mm_cvttss_si32 (v), _mm_cvt_ss2si (u), (long long) _mm_cvtss_si64 (v), (long long) _mm_cvttss_si64 (v));
  printf ("%d %d %lld %lld\n", _mm_cvtsd_si32 (d), _mm_cvttsd_si32 (d), (long long) _mm_cvtsd_si64 (e), (long long) _mm_cvttsd_si64 (d));
  printf ("%d %d\n", _mm_cvtss_si32 (_mm_set_ss (nan_f ())), _mm_cvttsd_si32 (_mm_set_sd (1e30)));
  printf ("%x %x %x\n", _mm_movemask_epi8 (q), _mm_movemask_ps (v), _mm_movemask_pd (d));
  printf ("%d %d %d\n", _mm_extract_epi16 (q, 0), _mm_extract_epi16 (q, 2), _mm_extract_epi16 (q, 7));
  printf ("%d %d %d\n", _mm_extract_epi8 (q, 0), _mm_extract_epi8 (q, 4), _mm_extract_epi8 (q, 15));
  printf ("%d %d %x\n", _mm_extract_epi32 (q, 1), _mm_extract_epi32 (q, 3), _mm_extract_ps (v, 1));
  printf ("%lld %lld\n", (long long) _mm_extract_epi64 (q, 0), (long long) _mm_extract_epi64 (q, 1));
  printf ("%d %d %d\n", _mm_testz_si128 (q, r), _mm_testc_si128 (q, r), _mm_testnzc_si128 (q, r));
  printf ("%d %d %d\n", _mm_testz_si128 (q, _mm_setzero_si128 ()), _mm_testc_si128 (q, q), _mm_test_all_ones (_mm_set1_epi32 (-1)));
  CMPS (v, u); CMPS (u, v); CMPS (v, v); CMPS (v, _mm_set_ss (nan_f ())); CMPS (_mm_set_ss (0.0f), _mm_set_ss (-0.0f));
  CMPD (d, e); CMPD (e, d); CMPD (d, d); CMPD (_mm_set_sd (nan_f ()), d);
  if (_mm_comilt_ss (v, u) && !_mm_testz_si128 (q, q)) printf ("cond\n");

  _mm_store_ss (fo + 1, v); _mm_store_sd (go + 1, d); printf ("%g %g %g %g %g\n", fo[0], fo[1], fo[2], go[0], go[1]);
  _mm_storel_pd (go, e); _mm_storel_epi64 ((__m128i *) lo, q); printf ("%g %g %lld %lld\n", go[0], go[1], lo[0], lo[1]);
  _mm_storeu_si64 (lo + 1, q); _mm_store_ss (fo, u); printf ("%lld %g\n", lo[1], fo[0]);
  k = 0; _mm_store_ss (&fo[k++], v); _mm_store_ss (&fo[k++], u); printf ("%d %g %g\n", k, fo[0], fo[1]);

  pf ("cvtsi32_ss", _mm_cvtsi32_ss (v, i)); pf ("cvtsi64_ss", _mm_cvtsi64_ss (v, l)); pf ("cvt_si2ss", _mm_cvt_si2ss (v, h));
  pd ("cvtsi32_sd", _mm_cvtsi32_sd (d, i)); pd ("cvtsi64_sd", _mm_cvtsi64_sd (d, l)); pf ("cvtsi32_ss big", _mm_cvtsi32_ss (v, 16777217));
  pv ("insert_epi32 0", _mm_insert_epi32 (q, i, 0)); pv ("insert_epi32 3", _mm_insert_epi32 (q, l, 3));
  pv ("insert_epi64 0", _mm_insert_epi64 (q, l, 0)); pv ("insert_epi64 1", _mm_insert_epi64 (q, i, 1));
  pv ("blendv_epi8", _mm_blendv_epi8 (q, r, _mm_setr_epi32 (0x80ff7f00, -1, 0, 0x00800080)));
  pf ("blendv_ps", _mm_blendv_ps (v, u, _mm_setr_ps (-1, 1, -0.0f, 0)));
  pd ("blendv_pd", _mm_blendv_pd (d, e, _mm_setr_pd (1, -0.0)));
  pd ("blendv_pd", _mm_blendv_pd (d, e, _mm_castsi128_pd (_mm_setr_epi32 (-1, 0, 0, -1))));

  /* each argument once, results used in one expression */
  calls = 0; pv ("once", _mm_set1_epi32 (next ())); pf ("once", _mm_set1_ps (next ()));
  k = 5; pv ("once", _mm_insert_epi32 (_mm_set1_epi32 (9), k++, 1)); printf ("%d %d\n", calls, k);
  printf ("%d\n", _mm_cvtsi128_si32 (_mm_set1_epi32 (3)) * 10 + _mm_movemask_ps (_mm_set1_ps (-1)));
  for (k = 0; k < 4; k++) v = _mm_add_ps (v, _mm_set1_ps (_mm_cvtss_f32 (v) * k));
  pf ("loop", v);
  /* overwriting its own operand */
  v = _mm_set_ps (fa[0], _mm_cvtss_f32 (v), fa[1], _mm_cvtss_f32 (u)); pf ("self", v);
  q = _mm_insert_epi32 (q, _mm_extract_epi32 (q, 3), 0); pv ("self", q);
}

int main (void)
{
  work (-5, 0x1122334455667788LL, 1.5f, -2.5, 200, -300);
  work (70000, -3, -0.0f, 1e-3, 7, 32767);
  return 0;
}
