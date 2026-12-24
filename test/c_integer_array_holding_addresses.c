#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
enum { A = 1, B = 6 };
int g[5] = { 1, 2, 3, 4, 5 }; int f(int x) { return x * 2; }
struct R { int a; uintptr_t p; long q[2]; } r = { 1, (uintptr_t)&g[2], { (long)g, (long)&f } };
static const uintptr_t t[] = { [2] = (uintptr_t)&g[1], (uintptr_t)f, A & B, sizeof(g) / sizeof(g[0]), (uintptr_t)(g + 3) };
static long m[2][2] = { { (long)&g[4], 5 }, { 6, (long)&r.a } };
unsigned fl[] = { sizeof(g), A & B, B & ~A, sizeof(g) / sizeof(g[0]) };
unsigned long long u = (unsigned long long)(uintptr_t)&g[1];
int main(void) {
  static uintptr_t st = (uintptr_t)&g[3]; static long sa[2] = { (long)&g[0], 3 };
  printf("%d %d %d %d\n", *(int *)r.p, *(int *)r.q[0], ((int (*)(int))r.q[1])(4), r.a);
  printf("%d %d %d %d %d %d %d\n", (int)(sizeof(t) / sizeof(t[0])), (int)t[0], *(int *)t[2], ((int (*)(int))t[3])(5), (int)t[4], (int)t[5], *(int *)t[6]);
  printf("%d %d %d %d\n", *(int *)m[0][0], (int)m[0][1], (int)m[1][0], *(int *)m[1][1]);
  printf("%u %u %u %u %d %d %d %d\n", fl[0], fl[1], fl[2], fl[3], *(int *)u, *(int *)st, *(int *)sa[0], (int)sa[1]);
  return 0; }
