/* arrays with more than one run-time bound: parameters, locals, rows, sizeof */
/* arrays with more than one run-time bound: parameters, locals, rows, sizeof */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
struct p { short x, y; char t[5]; };
static int calls; static int nx(int v) { calls++; return v; }
static void mul(int n, int m, int k, double a[n][m], double b[m][k], double c[n][k]) {
  for (int i = 0; i < n; i++) for (int j = 0; j < k; j++) { c[i][j] = 0; for (int l = 0; l < m; l++) c[i][j] += a[i][l] * b[l][j]; } }
static int row(const int *r, int m) { int s = 0; while (m--) s = s * 7 + *r++; return s; }
static int rows(int n, int m, int a[n][m]) { int s = row(a[n - 1], m) + *a[0] + **a + (*a)[1] + *(a[1] + 2); m = 99; a[1][0] += 5; ++a[1][1]; a[0][0]--; return s + a[1][0] * a[1][1]; }
static int three(int a, int b, int c, unsigned char q[a][b][c]) { int s = 0; for (int i = 0; i < a; i++) for (int j = 0; j < b; j++) for (int k = 0; k < c; k++) s += q[i][j][k] * (i * 100 + j * 10 + k); return s + (int)sizeof q[0] + (int)sizeof q[0][0] + (int)sizeof(q[0][0][0]) + q[a - 1][1][2]; }
static int recs(int n, int m, struct p r[][m + 1]) { r[1][m].y = 77; strcpy(r[1][0].t, "ab"); return r[n - 1][m].y + r[1][0].t[1] + (int)sizeof r[0] + (int)sizeof(*r) + (&r[1][1])->x; }
static const char *strs(int n, int m, const char *s[n][m]) { return s[n - 1][m - 1]; }
static int once(int n, int a[n][nx(3)]) { return a[1][1] + a[0][2]; }
static long big(int n, long long v[n][n]) { long t = 0; for (int i = 0; i < n; i++) t += v[i][i]; return t; }
int main(void) {
  double a[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } }, b[3][2] = { { 7, 8 }, { 9, 10 }, { 11, 12 } }, c[2][2]; mul(2, 3, 2, a, b, c); printf("%g %g %g %g\n", c[0][0], c[0][1], c[1][0], c[1][1]);
  int i3[3][4]; for (int i = 0; i < 12; i++) i3[i / 4][i % 4] = i + 1; int v0 = rows(3, 4, i3); printf("%d %d %d %d\n", v0, i3[1][0], i3[1][1], i3[0][0]);
  unsigned char q[2][3][4]; for (int i = 0; i < 24; i++) q[i / 12][i / 4 % 3][i % 4] = i * 3; printf("%d\n", three(2, 3, 4, q));
  struct p r[2][3]; memset(r, 0, sizeof r); r[1][1].x = 9; int v1 = recs(2, 2, r); printf("%d %d %s\n", v1, r[1][2].y, r[1][0].t);
  const char *s[2][2] = { { "a", "b" }, { "c", "dd" } }; puts(strs(2, 2, s)); int w[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } }; v1 = once(2, w); printf("%d %d\n", v1, calls);
  long long v[3][3] = { { 1LL << 33, 0, 0 }, { 0, 5, 0 }, { 0, 0, 6 } }; printf("%d\n", (int)(big(3, v) == (long)((1LL << 33) + 11)));
  for (int n = 1; n < 4; n++) { int m = n + 1, z[n][m], y[2][m], x[m][3], o = 5; for (int i = 0; i < n; i++) for (int j = 0; j < m; j++) z[i][j] = i * 10 + j; memset(y, 0, sizeof y); x[m - 1][2] = o; y[1][m - 1] = 4; y[1][0] = y[1][m - 1] + 1; m = 50;
    printf("%d %d %d %d %d %d %d %d\n", (int)sizeof z, (int)sizeof z[0], (int)sizeof y, (int)sizeof(x), (int)sizeof x[0], z[n - 1][n], y[1][0], x[n][2]); }
  int n = 2, k = 3, d3[n][k][n + 2]; for (int i = 0; i < n * k * (n + 2); i++) ((int *)d3)[i] = i; printf("%d %d %d %d\n", d3[1][2][3], d3[1][0][1], (int)sizeof d3, (int)sizeof d3[0]); return 0; }
