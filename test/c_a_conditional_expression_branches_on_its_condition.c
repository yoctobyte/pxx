/* The condition of `c ? a : b` branches like an `if` (each && / || leaf
   jumps, a compare fuses with its branch) instead of being computed as 0/1
   and tested. Every shape the branch must keep: short-circuit side effects,
   nested and chained conditionals, NaN compares, pointer, char and unsigned
   conditions, a condition that is a plain value, `!`, a comma, and the
   conditional as a condition itself. */
#include <stdio.h>

static int calls;
static int t (int v) { calls++; return v; }

struct file { int flags; };

static struct file *g (struct file *f) { return f && (f->flags & 4) ? 0 : f; }

int main (void) {
  struct file a = {4}, b = {1};
  double nan = 0.0 / 0.0, one = 1.0;
  unsigned u = 0x80000000u;
  char c = 'x';
  long r = 0;
  int i;
  printf ("%d %d %d\n", g (&a) == 0, g (&b) == &b, g (0) == 0);
  for (i = -2; i < 6; i++) {
    calls = 0;
    r = r * 7 + (t (i > 0) && t (i < 4) ? 10 : 20);
    r = r * 7 + (t (i < 0) || t (i == 3) ? 1 : 2);
    r = r * 7 + (!(i & 1) ? i : -i);
    r = r * 7 + (i ? (i > 2 ? 3 : 4) : 5);
    r = r * 7 + ((i > 1 ? i < 4 : i == -1) ? 6 : 8);
    r = r * 7 + ((t (0), i > 2) ? 9 : 11);
    r = r * 7 + calls;
  }
  printf ("%ld\n", r);
  printf ("%d %d %d %d\n", nan < one ? 1 : 0, !(nan < one) ? 1 : 0, nan != nan ? 1 : 0, nan == nan ? 1 : 0);
  printf ("%d %d %d\n", u ? 1 : 0, u > 5 ? 1 : 0, (int) u < 0 ? 1 : 0);
  printf ("%d %d\n", c == 'x' ? 1 : 0, c ? 'y' : 'n');
  printf ("%s\n", r > 0 && u ? "yes" : "no");
  return 0;
}
