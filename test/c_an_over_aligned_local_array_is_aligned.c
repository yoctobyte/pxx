/* aligned(32) and aligned(64) local arrays: the frame is only 16-aligned,
   so the slot offset could not give them; they are a pointer rounded up into
   a hidden buffer now, sizeof and & still the array. feature-c-an-over-aligned-local-is-not-aligned */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
typedef struct { double d[3]; } V;
static int f (int k) {
  char pad = 1;
  char b[5] __attribute__((aligned(32)));
  int w[7] __attribute__((aligned(64)));
  V v[2] __attribute__((aligned(32)));
  int s = 0, i;
  memset (b, k, sizeof b);
  for (i = 0; i < 7; i++) w[i] = i * k;
  v[1].d[2] = 2.5 * k;
  memset (&w, 0, sizeof (int));
  for (i = 0; i < 7; i++) s += w[i];
  return (int) (((uintptr_t) b % 32) + ((uintptr_t) w % 64) + ((uintptr_t) v % 32)) * 1000 +
         s + b[4] + (int) sizeof b + (int) sizeof w + (int) sizeof v + (int) v[1].d[2] + pad;
}
int main (void) {
  int i, t = 0;
  for (i = 1; i < 4; i++) t += f (i);
  printf ("%d %d\n", f (1), t);
  return 0;
}
