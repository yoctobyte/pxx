#include <emmintrin.h>
#include <cstdio>
int main () { __m128i a = _mm_set_epi32 (4, 3, 2, 1), b = _mm_set1_epi32 (2); int o[4]; _mm_storeu_si128 ((__m128i *) o, _mm_add_epi32 (a, b)); printf ("%d %d\n", o[0], o[3]); }
