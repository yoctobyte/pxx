/* SPDX-License-Identifier: Zlib */
/* A function name in parentheses, alone or under a cast, initialising a
   file-scope function pointer or a table of them: `(g)`, `(T)(g)`,
   `((T)(g))`. The C++ emitter writes the last form for every cast function
   name in a table; all three were dropped to null slots (no relocation in
   an object). `(f)(x)`, a call, must not be taken for a cast.
   Exit code 42 when all is well. */
static int g2 (int *p) { return p ? 1 : 7; }
typedef int (*F) (void);
int (*u1[1]) (void) = { (int (*)(void)) g2 };
int (*u2[1]) (void) = { ((int (*)(void))(g2)) };
int (*u3[2]) (void) = { (int (*)(void))(g2), (F)(g2) };
int (*u4) (void) = (int (*)(void))(g2);
int (*u5) (int *) = (g2);
F u6 = ((F)(&g2));
int main (void)
{
  int r = 0;
  if (u1[0] == (F) g2) r += 7;
  if (u2[0] == (F) g2) r += 7;
  if (u3[0] == (F) g2 && u3[1] == (F) g2) r += 7;
  if (u4 == (F) g2) r += 7;
  if (u5 == g2 && u5 (0) == 7) r += 7;
  if (u6 == (F) g2) r += 7;
  return r;
}
