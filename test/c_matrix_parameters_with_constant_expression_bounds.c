/* int a[][N] with N of an enumeration or an expression */
#include <stdio.h>
enum { N = 4 };
static int f(int a[][N]) { return a[1][2]; }
static int g(int a[][2 * 2]) { return a[2][1]; }
static int h(int a[3][sizeof(int)]) { return a[1][1] + (int)sizeof a[0]; }
static int k(char *a[2][3]) { return a[1][2][0]; }
int main(void) { int a[3][4]; for (int i = 0; i < 12; i++) a[0][i] = i; char *s[2][3] = { { "a", "b", "c" }, { "d", "e", "f" } }; printf("%d %d %d %c\n", f(a), g(a), h(a), k(s)); return 0; }
