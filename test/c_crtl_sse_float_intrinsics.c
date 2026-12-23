/* The float and double intrinsics of crtl's <xmmintrin.h>, <emmintrin.h> and
   <pmmintrin.h>, and the integer ones added with them, give gcc's results on
   ordinary and special values. A NaN is hashed as "a NaN": which operand's
   payload an operation keeps is the compiler's choice of operand order. */
#include <tmmintrin.h>
#include <stdio.h>
#include <string.h>
static unsigned long long h = 1469598103934665603ull;
static void byte (unsigned b) { h = (h ^ (b & 255)) * 1099511628211ull; }
static void add (const void *p, int n) { const unsigned char *b = p; while (n--) byte (*b++); }
static void addps (__m128 v) { unsigned u[4]; int i; memcpy (u, &v, 16); for (i = 0; i < 4; i++) { if ((u[i] & 0x7fffffff) > 0x7f800000) u[i] = 0x7fc00000; add (&u[i], 4); } }
static void addpd (__m128d v) { unsigned long long u[2]; int i; memcpy (u, &v, 16); for (i = 0; i < 2; i++) { if (u[i] << 1 > 0xffe0000000000000ull) u[i] = 0x7ff8000000000000ull; add (&u[i], 8); } }
static void addll (long long v) { add (&v, 8); }
static void show (const char *s) { printf ("%s %016llx\n", s, h); h = 1469598103934665603ull; }
static float fv[16]; static double dv[16];
static __m128 F (int i) { float f[4]; int k; for (k = 0; k < 4; k++) f[k] = fv[(i * 5 + k * 3) & 15]; return _mm_loadu_ps (f); }
static __m128d D (int i) { double d[2]; d[0] = dv[i & 15]; d[1] = dv[(i * 7 + 3) & 15]; return _mm_loadu_pd (d); }
#define P2(name) for (i = 0; i < 16; i++) for (j = 0; j < 16; j++) { addps (_mm_##name##_ps (F (i), F (j))); addps (_mm_##name##_ss (F (i), F (j))); \
  addpd (_mm_##name##_pd (D (i), D (j))); addpd (_mm_##name##_sd (D (i), D (j))); } show (#name)
#define V2(name) for (i = 0; i < 16; i++) for (j = 0; j < 16; j++) { addps (_mm_##name##_ps (F (i), F (j))); addpd (_mm_##name##_pd (D (i), D (j))); } show (#name)
#define C2(name) for (i = 0; i < 16; i++) for (j = 0; j < 16; j++) { __m128 r = _mm_##name##_ps (F (i), F (j)), s = _mm_##name##_ss (F (i), F (j)); \
  __m128d t = _mm_##name##_pd (D (i), D (j)), u = _mm_##name##_sd (D (i), D (j)); add (&r, 16); addll (_mm_cvtsi128_si32 (_mm_castps_si128 (s))); add (&t, 16); addll (_mm_cvtsi128_si64 (_mm_castpd_si128 (u))); \
  addps (_mm_movehl_ps (s, s)); addpd (_mm_unpackhi_pd (u, u)); } show (#name)
#define I2(name) for (i = 0; i < 16; i++) for (j = 0; j < 16; j++) byte (_mm_##name##_ss (F (i), F (j)) * 2 + _mm_##name##_sd (D (i), D (j))); show (#name)
#define N2(name) for (i = 0; i < 16; i++) for (j = 0; j < 16; j++) { __m128i a = _mm_castps_si128 (F (i)), b = _mm_castpd_si128 (D (j)), r = _mm_##name (a, b); add (&r, 16); } show (#name)
int main (void)
{
  static const float f0[16] = { 0, 1.5f, -2.25f, 1e30f, -1e-30f, 3, -7, 0.1f, 2147483648.0f, -2147483648.0f, 123456.78f, 2.5f, -3.5f, 1e-45f };
  int i, j, mode;
  union { unsigned u; float f; } q;
  for (i = 0; i < 16; i++) { fv[i] = f0[i]; dv[i] = f0[i] * 1.0000001; }
  q.u = 0x7f800000; fv[14] = q.f; dv[14] = q.f; q.u = 0x7fc00000; fv[15] = q.f; dv[15] = q.f; dv[13] = -0.0;
  P2 (add); P2 (sub); P2 (mul); P2 (div); P2 (min); P2 (max);
  V2 (and); V2 (andnot); V2 (or); V2 (xor); V2 (unpacklo); V2 (unpackhi); V2 (hadd); V2 (hsub); V2 (addsub);
  C2 (cmpeq); C2 (cmplt); C2 (cmple); C2 (cmpgt); C2 (cmpge); C2 (cmpunord); C2 (cmpord);
  C2 (cmpneq); C2 (cmpnlt); C2 (cmpnle); C2 (cmpngt); C2 (cmpnge);
  I2 (comieq); I2 (comilt); I2 (comile); I2 (comigt); I2 (comige); I2 (comineq);
  I2 (ucomieq); I2 (ucomilt); I2 (ucomile); I2 (ucomigt); I2 (ucomige); I2 (ucomineq);
  N2 (hadds_epi16); N2 (hsub_epi16); N2 (hsub_epi32); N2 (hsubs_epi16); N2 (sign_epi8); N2 (sign_epi16); N2 (sign_epi32);
  for (i = 0; i < 16; i++) { addps (_mm_sqrt_ps (F (i))); addps (_mm_sqrt_ss (F (i))); addpd (_mm_sqrt_pd (D (i))); addpd (_mm_sqrt_sd (D (i), D (i + 1))); }
  show ("sqrt");
  for (mode = 0; mode < 4; mode++)
    {
      _MM_SET_ROUNDING_MODE (mode << 13);
      for (i = 0; i < 16; i++)
        {
          __m128i r = _mm_cvtps_epi32 (F (i)), s = _mm_cvtpd_epi32 (D (i));
          add (&r, 16); add (&s, 16); addll (_mm_cvtss_si32 (F (i))); addll (_mm_cvtss_si64 (F (i))); addll (_mm_cvtsd_si32 (D (i))); addll (_mm_cvtsd_si64 (D (i)));
          addps (_mm_cvtpd_ps (D (i)));
        }
      byte (_MM_GET_ROUNDING_MODE () >> 13);
    }
  _MM_SET_ROUNDING_MODE (_MM_ROUND_NEAREST);
  show ("round");
  for (i = 0; i < 16; i++)
    {
      __m128i r = _mm_cvttps_epi32 (F (i)), s = _mm_cvttpd_epi32 (D (i)), t = _mm_castps_si128 (F (i));
      add (&r, 16); add (&s, 16); addll (_mm_cvttss_si32 (F (i))); addll (_mm_cvttss_si64 (F (i))); addll (_mm_cvttsd_si32 (D (i))); addll (_mm_cvttsd_si64 (D (i)));
      addps (_mm_cvtepi32_ps (t)); addpd (_mm_cvtepi32_pd (t)); addpd (_mm_cvtps_pd (F (i)));
      addps (_mm_cvtsd_ss (F (i), D (i))); addpd (_mm_cvtss_sd (D (i), F (i))); addps (_mm_cvtsi32_ss (F (i), i * 16777217)); addpd (_mm_cvtsi64_sd (D (i), i * 9007199254740993ll));
      byte (_mm_movemask_ps (F (i))); byte (_mm_movemask_pd (D (i)));
    }
  show ("convert");
  for (i = 0; i < 16; i++)
    {
      __m128 a = F (i), b = F (i + 1), c = F (i + 2), d = F (i + 3); __m128d e = D (i), g = D (i + 1); __m64 m; float o[4]; double w[2];
      addps (_mm_shuffle_ps (a, b, _MM_SHUFFLE (3, 0, 2, 1))); addpd (_mm_shuffle_pd (e, g, _MM_SHUFFLE2 (0, 1)));
      addps (_mm_movehl_ps (a, b)); addps (_mm_movelh_ps (a, b)); addps (_mm_move_ss (a, b)); addpd (_mm_move_sd (e, g));
      addps (_mm_movehdup_ps (a)); addps (_mm_moveldup_ps (a)); addpd (_mm_movedup_pd (e));
      _mm_storeh_pi (&m, a); addps (_mm_loadl_pi (b, &m)); _mm_storel_pi (&m, c); addps (_mm_loadh_pi (d, &m));
      _MM_TRANSPOSE4_PS (a, b, c, d); addps (a); addps (b); addps (c); addps (d);
      _mm_storer_ps (o, a); addps (_mm_loadr_ps (o)); addps (_mm_load1_ps (o)); addps (_mm_load_ss (o + 1)); _mm_store1_ps (o, b); addps (_mm_loadu_ps (o));
      _mm_storer_pd (w, e); addpd (_mm_loadr_pd (w)); addpd (_mm_loadh_pd (g, w)); addpd (_mm_loadl_pd (g, w)); addpd (_mm_loadu_pd (w)); addpd (_mm_load_sd (w));
      addps (_mm_setr_ps (1, 2, 3, i)); addps (_mm_set1_ps (i)); addps (_mm_set_ss (i)); addps (_mm_setzero_ps ()); addpd (_mm_setr_pd (i, 2)); addpd (_mm_set1_pd (i));
    }
  show ("moves");
  for (i = 0; i < 70; i += 3)
    {
      __m128i a = _mm_setr_epi8 (1, -2, 3, -4, 5, -6, 7, -8, 9, -10, 11, -12, 13, -14, 15, -16), n = _mm_cvtsi32_si128 (i), r; char buf[16];
      r = _mm_sll_epi16 (a, n); add (&r, 16); r = _mm_sll_epi32 (a, n); add (&r, 16); r = _mm_sll_epi64 (a, n); add (&r, 16);
      r = _mm_srl_epi16 (a, n); add (&r, 16); r = _mm_srl_epi32 (a, n); add (&r, 16); r = _mm_srl_epi64 (a, n); add (&r, 16);
      r = _mm_sra_epi16 (a, n); add (&r, 16); r = _mm_sra_epi32 (a, n); add (&r, 16);
      memset (buf, i, 16); _mm_maskmoveu_si128 (r, a, buf); add (buf, 16); _mm_storeu_si32 (buf, a); add (buf, 16);
      r = _mm_loadu_si32 (buf + 2); add (&r, 16); r = _mm_loadu_si16 (buf + 1); add (&r, 16);
    }
  show ("shifts");
  { /* estimates: only their accuracy is fixed */
    __m128 a = _mm_setr_ps (3, 0.7f, 100, 9), r = _mm_mul_ps (_mm_rcp_ps (a), a), s = _mm_rsqrt_ps (a); float o[4]; int ok = 1;
    s = _mm_mul_ps (_mm_mul_ps (s, s), a); _mm_storeu_ps (o, r); for (i = 0; i < 4; i++) ok &= o[i] > 0.999f && o[i] < 1.001f;
    _mm_storeu_ps (o, s); for (i = 0; i < 4; i++) ok &= o[i] > 0.999f && o[i] < 1.001f;
    printf ("estimates %d\n", ok);
  }
  return 0;
}
