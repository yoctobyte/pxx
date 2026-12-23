/* `(x & m) == 0` and `!= 0` with a constant mask branch on `test rax, m`
   (no and, no compare). The shapes whose flags must stay exact: signed and
   unsigned, char, long, negative values, the sign bit of an int, a mask
   that is the whole low word, and the peeled forms (!(x & m), ternary). */
#include <stdio.h>

struct file { int flags; unsigned short mode; };

static int f1 (int x) { if (x & 4) return 1; return 0; }
static int f2 (unsigned x) { if ((x & 0x80000000u) == 0) return 1; return 0; }
static int f3 (long x) { return (x & 0x7fffffffL) != 0 ? 1 : 0; }
static int f4 (signed char c) { if (!(c & 0x40)) return 1; return 0; }
static int f5 (struct file *f) { return f && (f->flags & 2) ? 7 : 9; }
static int f6 (struct file *f) { if (f->mode & 0x8000) return 1; return 0; }
static int f7 (int x) { unsigned u = (unsigned) x; while (u & 1) u >>= 1; return (int) u; }
static int f8 (long x) { if (x & 0x100000000L) return 1; return 0; }

int main (void) {
  int vals[] = {0, 1, 4, 5, -1, -4, -5, 0x40, 0x7fffffff, (int) 0x80000000u};
  struct file a = {2, 0x8000}, b = {5, 0x7fff};
  int i;
  for (i = 0; i < 10; i++)
    printf ("%d%d%d%d%d%d ", f1 (vals[i]), f2 ((unsigned) vals[i]), f3 (vals[i]),
            f4 ((signed char) vals[i]), f7 (vals[i]), f8 ((long) vals[i] * 3));
  printf ("\n%d %d %d %d %d\n", f5 (&a), f5 (&b), f5 (0), f6 (&a), f6 (&b));
  return 0;
}
