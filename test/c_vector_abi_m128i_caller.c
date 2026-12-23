#include "c_vector_abi_m128i.h"
int main (void)
{
  int o[4]; double d[2]; __m128i a = _mm_set_epi32 (0x1234567, 77, 0x7fffff01, 5), b = _mm_loadu_si128 ((const __m128i *) "0123456789abcdef");
  _mm_storeu_si128 ((__m128i *) o, g1 (a, b)); printf ("%x %x %x %x\n", o[0], o[1], o[2], o[3]);
  _mm_storeu_si128 ((__m128i *) o, g2 (0x5a, g1 (b, a))); printf ("%x %x %x %x\n", o[0], o[1], o[2], o[3]);
  { __m128d x = { 1.25, -3 }; x = g3 (x); printf ("%g %g\n", x[0], x[1]); }
  { union { int i[2]; __m64 m; } u; __m128 f = { 1, 2, 30, 4 }; u.i[0] = 1; u.i[1] = 12; printf ("%d\n", g4 (u.m, f)); }
  { __m128i e = a + b; e ^= a; printf ("%llx %llx %d\n", e[0], e[1], (int) sizeof (__m128i)); }
  return 0;
}
