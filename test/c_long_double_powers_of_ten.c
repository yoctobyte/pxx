/* (int)log10l(1000) was 2: crtl's log10(2) was one unit in the last place low */
#include <stdio.h>
#include <math.h>
int main(void) {
  long double v = 1, w = 1;
  for (int i = 0; i < 28; i++) { printf("%d%d ", (int)log10l(v), powl(10, i) == v); v *= 10; }
  printf("\n%d %d %d\n", (int)log2l(8), (int)cbrtl(27), (int)__builtin_log10l(100.0L));
  for (int i = 0; i < 12; i++) { printf("%d ", (int)cbrtl(w * w * w)); w *= 3; }
  printf("\n"); return 0;
}
