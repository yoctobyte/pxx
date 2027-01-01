#include <stdio.h>
int s = 1; static int q = 2; int arr[2] = { 1, 2 };
int a(void) { static int s = 10; for (int i = 0; i < 2; i++) { static int s; static int arr[5] = { 9 }; s++; arr[0]++; q += arr[0] + sizeof arr; } s++; return s + arr[0]; }
int b(void) { s++; return s * 100 + arr[1]; }
int c(void) { { static const char *s = "xy"; if (*s == 'x') q++; } return s; }
int d(void) { if (1) { static int q = 7; q++; } return q; }
int *e(void) { int *p; { static int s = 40; s++; p = &s; } { static int s = 50; s++; *p += s; } return p; }
int f(void) { static int n; int r = n++; { static struct { int n; } n = { 5 }; r += n.n++; } return r * 10 + n; }
int g(int z) { return ({ static int z = 3; z++; }) + z; }
int main(void) { printf("%d %d ", a(), b()); printf("%d %d ", a(), b()); printf("%d %d %d ", c(), d(), q); printf("%d ", *e()); printf("%d %d %d ", *e(), f(), f()); printf("%d %d\n", g(1), g(1)); return 0; }
