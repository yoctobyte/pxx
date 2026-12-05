/* `(int) (float constant expression)` is an integer constant, folded at
   compile time as gcc folds it. GRUB's jpeg.c IDCT multiplies by
   `(int) ((0.541196100) * (1L << 8) + 0.5)`. pxx emitted float arithmetic
   for it, which --freestanding refuses. In a static initializer the
   integer folder read the float leaf as 0, so the value was silently 0. */
#include <stdio.h>
#define CONST(x) ((int) ((x) * (1L << 8) + 0.5))
static const int k = CONST(1.847759065);
static const int neg = (int) (-2.75);
static const unsigned u = (unsigned) (3.5 * 2);
static const long big = (long) (1.5 * (1L << 40));
int f(int t) { return t * CONST(0.541196100); }
int g(void) { return (int) (2.9) + (int) (-(7.5 / 2)); }
int main(void)
{
  printf("%d %d %u %ld | %d %d %d\n", k, neg, u, big, f(1), f(-3), g());
  return 0;
}
