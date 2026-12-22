#include <stdlib.h>
#include <stdio.h>
#include <string.h>
// gcc's tsystem.h redeclares libc functions without glibc's noexcept: every
// call was ambiguous
extern void *malloc (size_t);
extern "C" { extern void *calloc (size_t, size_t); extern void free (void *); }
void two (int) noexcept;
template <class T> int three (T) noexcept;
template <class T> int three (T) noexcept { return 3; }
void two (int k) noexcept { printf ("two %d\n", k); }
int main () {
  char *p = (char *) malloc (4);
  int *q = (int *) calloc (2, 4);
  strcpy (p, "ok");
  printf ("%s %d %d\n", p, q[1], three (1));
  two (2);
  printf ("%d %d\n", (int) noexcept (malloc (1)), (int) noexcept (two (1)));
  free (p);
  free (q);
}
