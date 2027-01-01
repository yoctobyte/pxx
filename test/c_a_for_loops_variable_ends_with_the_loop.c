#include <stdio.h>
int a1(int n) { int r = 0; for (int n = 0; n < 3; n++) r += n; return r * 10 + n; }
int a2(int n) { int r = 0; for (int n = 0; n < 3; n++) { int n = 5; r += n; } return r * 10 + n; }
int a3(int n) { int r = 0; for (int n = 0, x = 2; n < 3; n++) r += x; return r * 10 + n; }
int a4(void) { int n = 1, r = 0; for (int n = 0; n < 3; n++) { int n = 5; r += n; } return r * 10 + n; }
int a5(void) { int n = 1, r = 0; for (int i = 0, n = 7; i < 3; i++) { r += n; } return r * 10 + n; }
int a6(void) { int n = 1; { int n = 2; { int n = 3; n++; } n++; if (n != 3) return -1; } return n; }
int a7(void) { int n = 1, r = 0; for (int n = 0; n < 2; n++) for (int n = 0; n < 3; n++) r++; return r * 10 + n; }
int a8(int n) { int r = 0; for (int n = 0, *p = &n; *p < 3; n++) { r += *p; } return r * 10 + n; }
int a9(int n) { int r = 0; for (int k = 0, n = 4; k < n; k++) { int k = 1; r += k + n; } for (int k = 0; k < n; k++) r++; return r * 10 + n; }
int main(void) { printf("%d %d %d %d %d %d %d %d %d\n", a1(1), a2(1), a3(1), a4(), a5(), a6(), a7(), a8(1), a9(1)); return 0; }
