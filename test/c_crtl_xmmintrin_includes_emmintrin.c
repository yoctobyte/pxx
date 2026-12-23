/* <xmmintrin.h> brings <emmintrin.h>, as gcc's and clang's do */
#include <xmmintrin.h>
#include <stdio.h>
int main(void)
{
  int a[4] = { 1, 2, 3, 4 }, b[4];
  _mm_storeu_si128((__m128i *)b, _mm_shuffle_epi32(_mm_loadu_si128((__m128i *)a), _MM_SHUFFLE(0, 1, 2, 3)));
  printf("%d %d %d %d\n", b[0], b[1], b[2], b[3]);
  return 0;
}
