#include <stdio.h>
int x = 10; int y = 5; static int z = 3; int fn(int a) { return a + 1; }
int f(int x) { { extern int x; x++; } return x; }
int g(void) { int y = 1; { extern int y; y += 7; } return y; }
int h(void) { int z = 1; { int fn(int); z = fn(z); } return z; }
int m(void) { extern int x; x += 100; { int x = 3; x++; { extern int x; x += 1000; } x++; if (x != 5) return -1; } return x; }
int main(void) { int a = f(20), b = g(), c = h(), d = m(); printf("%d %d %d %d %d %d\n", a, x, b, y, c, d); return 0; }
