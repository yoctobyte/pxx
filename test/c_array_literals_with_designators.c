/* an unsized array literal with designators, its size, and _Alignof as a size_t argument */
#include <stdio.h>
#include <stddef.h>
struct P { int x, y; };
static void sh(const int *p, int n) { for (int i = 0; i < n; i++) printf("%d ", p[i]); puts(""); }
int main(void) {
  sh((int[]){ [3] = 4, 5 }, 5); sh((int[6]){ [1] = 2, 3, [5] = 9 }, 6); sh((int[]){ 1, [2] = 3, [0] = 7 }, 3); sh((int[4]){ 1 }, 4); sh((int[]){ [0 ... 2] = 6, 8 }, 4);
  struct P *q = (struct P[]){ [1] = { 3, 4 }, { .y = 6 } }; sh(&q->x, 6); printf("%zu %zu\n", sizeof (int[]){ [3] = 4, 5 }, sizeof (struct P[]){ [4] = { 1 } } / sizeof(struct P));
  char *s = (char[]){ [2] = 'x', [0] = 'a', 'b', [3] = 0 }; puts(s); double *d = (double[]){ [2] = 1.5 }; printf("%g %g\n", d[0], d[2]); const char **n = (const char *[]){ [1] = "one", [0] = "zero" }; printf("%s %s\n", n[0], n[1]);
  int (*m)[2] = (int[][2]){ [1] = { 5, 6 }, { [1] = 8 } }; sh(m[0], 6); printf("%d %zu %d\n", 1, _Alignof(double), 7); printf("%zu %d\n", __alignof__(int), 8);
  return 0; }
