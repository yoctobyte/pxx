/* SPDX-License-Identifier: Zlib */
/* A local struct array whose initializer elements are parenthesized comma
   expressions: the element counter split at every comma, parentheses or not,
   counted 8 elements for 2 and let the count beat the declared size, so
   sizeof (a) was 16 for 4. gcc's insn-modes.cc, lowered from C++, copies each
   poly_uint16 table with a loop to sizeof of such an array, which then wrote
   1040 bytes into 260 and zeroed gcc's mode_precision table. Exit code 42
   when sizes and values are gcc's. */
struct P { unsigned short c[1]; } __attribute__ ((packed, aligned (2)));
struct S { int x, y; };
static void mk (struct P *p, int *v) { p->c[0] = (unsigned short) *v; }
static int id (int a, int b) { return a + b; }

int main (void)
{
  struct P t0, t2; int t1, t3;
  struct P a[2] = { (mk (&t0, (t1 = 7, &t1)), t0), (mk (&t2, (t3 = 9, &t3)), t2) };
  struct S s[2] = { { id (1, 2), (0, 4) }, { (5, id (2, 3)), 6 } };
  struct S u[] = { { id (1, 1), 2 }, { (3, 3), 4 }, { 5, 6 } };
  int bad = 0;
  if (sizeof (a) != 4 || a[0].c[0] != 7 || a[1].c[0] != 9) bad |= 1;
  if (sizeof (s) != 16 || s[0].x != 3 || s[0].y != 4 || s[1].x != 5 || s[1].y != 6) bad |= 2;
  if (sizeof (u) != 24 || u[0].x != 2 || u[1].x != 3 || u[2].y != 6) bad |= 4;
  return bad ? bad : 42;
}
