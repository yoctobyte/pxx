/* crtl's <immintrin.h>: SSE4.1, SSE4.2, AES-NI and the carry-less multiply
   give what gcc's do on a set of random and special vectors. */
#include <immintrin.h>
#include <stdio.h>
#include <string.h>
static unsigned seed = 12345;
static unsigned rnd (void) { seed = seed * 1103515245u + 12345u; return seed >> 8; }
static unsigned long long h = 1469598103934665603ull;
static void add (const void *p, int n) { const unsigned char *b = p; while (n--) h = (h ^ *b++) * 1099511628211ull; }
static void show (const char *s) { printf ("%s %016llx\n", s, h); h = 1469598103934665603ull; }
static __m128i in[24];
#define EACH1(name, expr) for (i = 0; i < 24; i++) { __m128i a = in[i], r = expr; add (&r, 16); } show (name)
#define EACH2(name, expr) for (i = 0; i < 24; i++) for (j = 0; j < 24; j++) \
  { __m128i a = in[i], b = in[j], r = expr; add (&r, 16); } show (name)
#define EACHI(name, expr) for (i = 0; i < 24; i++) for (j = 0; j < 24; j++) \
  { __m128i a = in[i], b = in[j]; long long r = expr; add (&r, 8); } show (name)
int main (void)
{
  int i, j;
  for (i = 0; i < 24; i++)
    {
      unsigned char *p = (unsigned char *) &in[i];
      for (j = 0; j < 16; j++) p[j] = i == 0 ? 0 : i == 1 ? 255 : i == 2 ? 128 : i < 8 ? "ab cab\0dQa bcaZa"[(j + i) & 15] : rnd ();
    }
  EACH2 ("mullo32", _mm_mullo_epi32 (a, b));
  EACH2 ("mul32", _mm_mul_epi32 (a, b));
  EACH2 ("cmpeq64", _mm_cmpeq_epi64 (a, b));
  EACH2 ("cmpgt64", _mm_cmpgt_epi64 (a, b));
  EACH2 ("packus32", _mm_packus_epi32 (a, b));
  EACH2 ("minmax8", _mm_sub_epi8 (_mm_max_epi8 (a, b), _mm_min_epi8 (a, b)));
  EACH2 ("minmaxu16", _mm_sub_epi16 (_mm_max_epu16 (a, b), _mm_min_epu16 (a, b)));
  EACH2 ("minmax32", _mm_sub_epi32 (_mm_max_epi32 (a, b), _mm_min_epi32 (a, b)));
  EACH2 ("minmaxu32", _mm_sub_epi32 (_mm_max_epu32 (a, b), _mm_min_epu32 (a, b)));
  EACH1 ("minpos", _mm_minpos_epu16 (a));
  EACH1 ("sx", _mm_xor_si128 (_mm_xor_si128 (_mm_cvtepi8_epi16 (a), _mm_cvtepi8_epi32 (a)), _mm_cvtepi8_epi64 (a)));
  EACH1 ("sx2", _mm_xor_si128 (_mm_xor_si128 (_mm_cvtepi16_epi32 (a), _mm_cvtepi16_epi64 (a)), _mm_cvtepi32_epi64 (a)));
  EACH1 ("zx", _mm_xor_si128 (_mm_xor_si128 (_mm_cvtepu8_epi16 (a), _mm_cvtepu8_epi32 (a)), _mm_cvtepu8_epi64 (a)));
  EACH1 ("zx2", _mm_xor_si128 (_mm_xor_si128 (_mm_cvtepu16_epi32 (a), _mm_cvtepu16_epi64 (a)), _mm_cvtepu32_epi64 (a)));
  EACH2 ("blendv", _mm_blendv_epi8 (a, b, in[(i + j) % 24]));
  EACH2 ("blend16", _mm_blend_epi16 (a, b, 0xA5));
  EACH2 ("mpsadbw", _mm_mpsadbw_epu8 (a, b, 5));
  EACHI ("extract", _mm_extract_epi8 (a, 13) * 3 + _mm_extract_epi32 (b, 2) + _mm_extract_epi64 (a, 1));
  EACH2 ("insert", _mm_insert_epi64 (_mm_insert_epi32 (_mm_insert_epi8 (a, 300, 1), 77, 1), _mm_cvtsi128_si64 (b), 1));
  EACHI ("ptest", _mm_testz_si128 (a, b) + 2 * _mm_testc_si128 (a, b) + 4 * _mm_testnzc_si128 (a, b) + 8 * _mm_test_all_ones (a));
  EACHI ("crc", _mm_crc32_u64 (_mm_crc32_u32 (_mm_crc32_u16 (_mm_crc32_u8 (i, j), _mm_extract_epi16 (a, 3)), _mm_cvtsi128_si32 (b)), _mm_cvtsi128_si64 (a)));
  EACHI ("popcnt", _mm_popcnt_u32 (_mm_cvtsi128_si32 (a)) + 100 * _mm_popcnt_u64 (_mm_cvtsi128_si64 (b)));
  EACHI ("istri", _mm_cmpistri (a, b, _SIDD_UBYTE_OPS | _SIDD_CMP_EQUAL_ANY));
  EACHI ("istri2", _mm_cmpistri (a, b, _SIDD_UWORD_OPS | _SIDD_CMP_EQUAL_ORDERED | _SIDD_MOST_SIGNIFICANT));
  EACH2 ("istrm", _mm_cmpistrm (a, b, _SIDD_CMP_RANGES | _SIDD_UNIT_MASK));
  EACHI ("estri", _mm_cmpestri (a, 5, b, 11, _SIDD_CMP_EQUAL_EACH | _SIDD_NEGATIVE_POLARITY));
  EACH2 ("estrm", _mm_cmpestrm (a, 7, b, 16, _SIDD_CMP_EQUAL_ANY));
  EACH2 ("aesenc", _mm_aesenclast_si128 (_mm_aesenc_si128 (a, b), b));
  EACH2 ("aesdec", _mm_aesdeclast_si128 (_mm_aesdec_si128 (a, _mm_aesimc_si128 (b)), b));
  EACH1 ("aeskey", _mm_aeskeygenassist_si128 (a, 0x1b));
  EACH2 ("clmul", _mm_xor_si128 (_mm_clmulepi64_si128 (a, b, 0x10), _mm_clmulepi64_si128 (a, b, 0x01)));
  {
    static const float f[4] = { 1.5f, -2.5f, 0.49f, -1e9f };
    static const double d[2] = { -0.5, 2.75 };
    __m128 x, y; __m128d u, v;
    memcpy (&x, f, 16); memcpy (&u, d, 16);
    y = _mm_floor_ps (x); add (&y, 16); y = _mm_ceil_ps (x); add (&y, 16);
    y = _mm_round_ps (x, _MM_FROUND_TO_ZERO | _MM_FROUND_NO_EXC); add (&y, 16);
    y = _mm_dp_ps (x, y, 0x71); add (&y, 16); y = _mm_blend_ps (x, y, 6); add (&y, 16);
    y = _mm_insert_ps (x, y, 0x98); add (&y, 16); y = _mm_blendv_ps (x, y, x); add (&y, 16);
    y = _mm_ceil_ss (x, y); add (&y, 16);
    v = _mm_floor_pd (u); add (&v, 16); v = _mm_round_pd (u, _MM_FROUND_NINT); add (&v, 16);
    v = _mm_dp_pd (u, v, 0x33); add (&v, 16); v = _mm_floor_sd (u, v); add (&v, 16);
    v = _mm_blendv_pd (u, v, v); add (&v, 16);
    show ("float");
  }
  return 0;
}
