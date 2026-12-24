/* An array of function pointers: as a typedef (`typedef int (*ft[4])(int)`),
   as a parameter of that typedef, and spelled out as a parameter
   (`int (*fp[4])(int)`). The typedef lost its dimension (sizeof 8), and the
   parameters had no element signature, so `(*fp[i])(i)` was refused
   (c-testsuite 00209.c). */
#include <stdio.h>
typedef int (*fptr4[4])(int);
static int a (int x) { return x + 1; }
static int b (int x) { return x * 10; }
static int f4 (fptr4 fp, int i) { return (*fp[i])(i); }
static int f4b (fptr4 fp, int i) { return fp[i](i); }
static int f4c (int (*fp[4])(int), int i) { return (*fp[i])(i); }
static int f4d (int (*fp[4])(int), int i) { return fp[i](i); }
int main (void) {
  fptr4 t = { a, b, a, b };
  int (*u[4])(int) = { b, a, b, a };
  printf ("%d %d\n", (int) sizeof (fptr4), (int) sizeof t);
  printf ("%d %d %d %d %d\n", f4 (t, 1), f4b (t, 2), f4c (u, 3), f4d (u, 0), (*t[3])(5));
  return 0;
}
