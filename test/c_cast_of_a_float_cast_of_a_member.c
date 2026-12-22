/* `(T) (double) v->m` is a cast of a cast, not a float constant group
   (systemd sd-json.c); a constant one still folds as gcc does */
#include <stdio.h>
#include <stdint.h>
typedef struct { union { int64_t integer; double real; } value; } V;
static int f(V *v) { return (int64_t) (double) v->value.integer == v->value.integer; }
static int g(V *v) { return (int) (double) v->value.real; }
int main(void)
{
  V a, b; a.value.integer = 5; b.value.real = 7.75;
  int k = (int) (0.541196100 * (1L << 8) + 0.5), c = (int) (double) 3, d = (int) (double) (7) / 2;
  printf("%d %d %d %d %d\n", f(&a), g(&b), k, c, d);
  return 0;
}
