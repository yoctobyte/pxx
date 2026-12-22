/* int (*f (void)) { .. }: redundant parentheses, a function returning int *.
   It was read as returning a function pointer, so *f () was a no-op deref
   and ++*f () "not an lvalue". bug-c-a-parenthesized-function-declarator-returns-a-function-pointer */
#include <stdio.h>
static int g = 4;
static double h = 1.5;
static int (*f (void)) { return &g; }
static double (*fd (void)) { return &h; }
int main (void) {
  ++(*f ());
  (*f ())++;
  --*f ();
  ++*fd ();
  *f () += 3;
  printf ("%d %g %d\n", g, h, ++(*f ()));
  return 0;
}
