// equal to g++: a declaration as a for loop's condition (gcc cp/module.cc's
// `for (tree *chain = &res; tree value = tree_node (); chain = &TREE_CHAIN (*chain))`)
// is declared afresh each round; `continue` reaches the step; a class-typed one
// (explicit operator bool) is destroyed every round, on the way out too. The step
// sees the condition variable (module.cc: `probe = linemap_lookup (line_table, from)`).
#include <stdio.h>
static int vals[] = { 3, 5, 7, 0 };
static int pos, dtors;
static int next () { return vals[pos++]; }
struct tok { int v; explicit operator bool () const { return v != 0; } ~tok () { dtors++; } };
static tok next_tok () { return tok { next () }; }
int main () {
  int sum = 0, n = 0, steps = 0;
  for (int *chain = &n; int value = next (); chain = &n, steps++)
    { if (value == 5) continue; sum += value; (*chain)++; }
  pos = 0;
  int m = 0;
  for (int i = 0; tok t = next_tok (); i++) { if (t.v == 3) continue; m += t.v + i; }
  pos = 0;
  int last = 0, seen = 0;
  for (int k = 0; int w = next (); last = w + k)
    { k++; if (w == 5) continue; seen += w; }
  printf ("%d %d %d %d %d %d %d\n", sum, n, steps, m, dtors, last, seen);
  return 0;
}
