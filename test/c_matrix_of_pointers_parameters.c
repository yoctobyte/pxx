/* char *a[2][3] as a parameter */
#include <stdio.h>
#include <string.h>
struct s { int x; const char *n; };
static int a1(char *a[2][3]) { return a[1][2][0] + *a[1][0]; }
static int a2(struct s *a[][2], int n) { int t = 0; for (int i = 0; i < n; i++) for (int j = 0; j < 2; j++) t = t * 10 + a[i][j]->x; return t + (int)strlen(a[1][0]->n); }
static const char *a3(const char *const a[][2], int i) { return a[i][1]; }
static int a4(char ***a[2][2]) { return ***a[1][1]; }
static int a5(int *a[2][2][2]) { return *a[1][0][1] * 10 + a[1][1][0][0]; }
static void a6(char *a[][3]) { a[1][1] = "changed"; }
static int a7(char *a[][3]) { return (int)sizeof a[0] / (int)sizeof a[0][0]; }
int main(void) {
  char *s[2][3] = { { "a", "b", "c" }, { "d", "e", "f" } }; printf("%d\n", a1(s)); a6(s); puts(s[1][1]); printf("%d\n", a7(s));
  struct s p = { 1, "pp" }, q = { 2, "qqq" }, r = { 3, "r" }; struct s *m[2][2] = { { &p, &q }, { &q, &r } }; printf("%d\n", a2(m, 2));
  const char *const t[][2] = { { "k0", "v0" }, { "k1", "v1" }, { "k2", "v2" } }; puts(a3(t, 2));
  char *c = "zed", **cc = &c; char ***d[2][2] = { { 0, 0 }, { 0, &cc } }; printf("%d\n", a4(d));
  int v[8] = { 0, 1, 2, 3, 4, 5, 6, 7 }; int *e[2][2][2]; for (int i = 0; i < 8; i++) e[0][0][i] = &v[i]; printf("%d\n", a5(e)); return 0; }
