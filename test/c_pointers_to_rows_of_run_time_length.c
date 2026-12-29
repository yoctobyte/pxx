/* int (*p)[m], 3-D arrays, arithmetic on and addresses of rows, with bounds known at run time */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int sum(int n, int m, int a[n][m]) { int s = 0; for (int i = 0; i < n; i++) for (int j = 0; j < m; j++) s += a[i][j]; return s; }
static int row(int m, int (*r)[m]) { return (*r)[m - 1] + r[1][0]; }
static double tr(int n, double a[][n]) { double t = 0; for (int i = 0; i < n; i++) t += a[i][i]; return t; }
static int cube(int a, int b, int c, int v[a][b][c]) { return v[a - 1][b - 1][c - 1] + *v[1][1] + **v[0]; }
int main(void) {
  int n = 3, m = 4; int a[n][m]; for (int i = 0; i < n; i++) for (int j = 0; j < m; j++) a[i][j] = i * 10 + j;
  printf("%d %d %d\n", sum(n, m, a), row(m, a), row(m, a + 1)); printf("%d %d %d\n", *a[1], *(a[2] + 1), (*(a + 2))[3]); printf("%d %d\n", **(a + 1), *(*(a + 1) + 2));
  int (*p)[m] = a; p++; printf("%d %d %td\n", (*p)[2], p[1][1], p - a); printf("%zu %zu %zu\n", sizeof a, sizeof a[0], sizeof *p); int (*q)[m] = malloc(n * sizeof *q); memcpy(q, a, sizeof a); printf("%d\n", q[2][3]); printf("%d\n", sum(n, m, q)); free(q);
  int c[2][n][m]; memset(c, 0, sizeof c); c[1][2][3] = 5; c[1][1][0] = 6; c[0][0][0] = 1; printf("%d %d\n", cube(2, n, m, c), sum(n, m, c[1])); int *f = &a[1][1]; printf("%d %d\n", f[1], *(f + m)); int (*e)[m] = &a[2]; printf("%d\n", (*e)[0]);
  double d[n][n]; for (int i = 0; i < n * n; i++) d[0][i] = i; printf("%g\n", tr(n, d)); for (int (*r)[m] = a; r < a + n; r++) printf("%d ", (*r)[0]); puts(""); char *(*s)[n] = calloc(2, sizeof *s); s[1][2] = "z"; printf("%s\n", s[1][2]);
  return 0; }
