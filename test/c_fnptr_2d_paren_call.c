/* SPDX-License-Identifier: Zlib */
/* Calls through a 2-D array of function pointers indexed through
   parentheses: `(ops[1])[0](5, 2)`, `(((ops)[j])[i])(5, 2)`. The lone
   inner subscript is the row, decayed, and the call found no signature
   under it: "expected ')'" in an argument, a garbage call in an
   initializer. gcc's i386-expand.cc calls through such tables.
   Exit code 42 when all is well. */
static int add (int a, int b) { return a + b; }
static int sub (int a, int b) { return a - b; }
static int (*ops[2][2]) (int, int) = { { add, sub }, { sub, add } };
static int pass (int v) { return v; }
int main (void)
{
  int i = 1, j = 0, r = 0;
  int (*loc[2][2]) (int, int) = { { sub, add }, { add, sub } };
  int x = (ops[1])[0](5, 2);
  if (x == 3) r += 6;
  if (pass ((((ops)[j])[i])(5, 2)) == 3) r += 6;
  if (pass (((ops[1])[0])(5, 2)) == 3) r += 6;
  if (pass (ops[1][1](5, 2)) == 7) r += 6;
  if ((loc[1])[0](5, 2) == 7) r += 6;
  if (pass ((((loc)[i])[i])(5, 2)) == 3) r += 6;
  if (((ops[0])[0])(20, 1) == 21) r += 6;
  return r;
}
