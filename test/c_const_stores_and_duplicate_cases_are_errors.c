/* a store to a const object, two labels of a switch alike.
   Each CASE is an error; without one it compiles and runs. */
#include <stdio.h>
struct S { int a; }; static const int k = 3, arr[3] = { 1, 2, 3 }; static const char *p = "abc"; static const char *const q = "q"; const struct S cs = { 4 }; static const char *names[2] = { "a", "b" }; const char *const cn[2] = { "x", "y" }; typedef const int CI; static CI ci = 6; static int m[2][2]; static int *const ip = &m[0][0]; extern const int later;
int main(void) { int x = 2;
#if CASE == 1
  k = 4;
#elif CASE == 2
  arr[1] = 4;
#elif CASE == 3
  q = p;
#elif CASE == 4
  k++;
#elif CASE == 5
  ++k;
#elif CASE == 6
  k += 2;
#elif CASE == 7
  switch (x) { case 1: break; case 2: case 1: break; }
#elif CASE == 8
  switch (x) { default: break; case 2: break; default: break; }
#elif CASE == 9
  switch (x) { case 1 ... 5: break; case 3: break; }
#endif
  p = "def"; p++; names[1] = p; *ip = 5; m[1][1] = 7; int k = 1; k = 2; { const struct S *s = &cs; s = &cs; x += s->a; }
  switch (x) { case 1: switch (k) { case 1: puts("n1"); break; case 2: puts("n2"); default: ; } break; case 6: switch (k) { case 1: puts("n1"); break; case 2: puts("n2"); default: ; } case 7 ... 9: puts("7"); break; case -1: default: puts("d"); }
  printf("%s %s %d %d %d %d\n", p, names[1], m[0][0], m[1][1], k, x); return 0; }
const int later = 1;
