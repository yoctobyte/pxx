/* &v of a variable-length array is the array: it was the address of the
   hidden pointer v is lowered to, and memset (&v, 0, sizeof v) wrote over
   the frame. bug-c-the-address-of-a-vla-is-its-hidden-pointer-slot */
#include <stdio.h>
#include <string.h>
int main (int argc, char **argv) {
  int n = argc + 3, guard = 77;
  char v[n];
  memset (&v, 'a', sizeof v);
  v[n - 1] = 0;
  printf ("%d %d %s %d\n", (char *) &v == v, (int) sizeof v, v, guard);
  return 0;
}
