#include <stdio.h>
#include <stddef.h>
int v = 1; enum { E1 = 1, E2 }; struct S { int a; }; union U { int i; char c[9]; }; static int cnt; int arr[3] = { 1, 2, 3 };
int t1(void) { struct S { char c[7]; }; struct S q; { struct S; struct S *p; struct S { short h[9]; } r; p = &r; return sizeof q * 100 + sizeof *p; } }
int t2(void) { enum { E2 = 50, E3 }; { enum { E3 = 9 }; v += E3; } return E1 + E2 + E3; }
int t3(int arr[], int v) { int s = sizeof arr; { int arr[4]; s += sizeof arr; } for (int i = 0; i < v; i++) s += arr[i]; return s + v; }
int t4(void) { static int cnt = 5; { static int cnt = 50; cnt++; } cnt++; { extern int v; v++; } return cnt; }
int t5(int n) { switch (n) { case 1: { int n = 8; cnt += n; } break; default: for (int v = 0; v < 2; v++) cnt += v; cnt += v * 0 + n; } return cnt + n; }
int t6(x, y) short x; char y; { int z = x; { float x = 1.5f; z += (int)(x * 2); } return z + y + sizeof x; }
int t7(int n, int (*cb)(int n, int v), int m[n][v]) { int sizeof_ = sizeof m[0]; return cb(n, 2) + sizeof_; }
int cb1(int a, int b) { return a * 10 + b; }
int t8(void) { int v = v = 3; int w = sizeof(int[v]); do { int v = 1; w += v; } while (v++ < 4); if (v) { int v = 100; w += v; } else { int v = 200; w += v; } return v + w; }
int t9(void) { int a = 1, b = a + 1, *p = &a, c[] = { a, b, *p }; struct { int a, b; } s = { b, a }; int d = s.a + sizeof c; { struct S a = { 7 }; d += a.a; } return d + a; }
int ta(void) { int r = 0; for (struct S { int q; } s = { 0 }; s.q < 3; s.q++) { struct S t = s; r += t.q; } struct S z = { 4 }; return r + z.a; }
int tb(void) { int i = 7; { int j = i, i = 2; cnt = j * 10 + i; } for (int i = i = 0, j = 5; i < j; i++, j--) cnt += i; return cnt + i; }
int tc(int n) { int f(int), g = 2; { int n = f(3); g += n; } goto out; { int n; out: n = 4; g += n; } return g + n; } int f(int a) { return a * a; }
int td(void) { int E1 = 9; { enum { v = 77 }; E1 += v; } return E1 + v; }
typedef struct S S; int te(void) { int S = 3; struct S s = { S }; return s.a + sizeof(struct S) + S; }
int tf(S S) { return S.a + (int)offsetof(union U, c); } struct W { struct S S; int E1; enum { IN = 6 } e; }; int tg(void) { struct W w = { { 1 }, 2, IN }; return w.S.a + w.E1 + w.e + IN; }
int main(void) { int m[1][9]; S s0 = { 12 };
 printf("%d %d %d\n", t1(), t2(), v); printf("%d\n", t3(arr, 2)); printf("%d ", t4()); printf("%d %d\n", t4(), v); printf("%d ", t5(1)); printf("%d\n", t5(3)); printf("%d %d %d %d %d\n", t6(3, 4), t7(1, cb1, (void *)m), t8(), t9(), ta());
 printf("%d %d %d %d %d %d\n", tb(), tc(5), td(), te(), tf(s0), tg()); return 0; }
