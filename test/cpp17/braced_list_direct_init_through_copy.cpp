// `T x ({a, b})`: one braced list in a direct-initialization makes a T,
// which the implicit copy/move constructor takes, both for a class with
// a constructor (gcc tree-if-conv `scalar_cond_masked_key pred_cond
// ({ cond, 1 });`) and for an aggregate.
#include <stdio.h>
struct key { key (int t, unsigned n) : n (n) { v = t * 2; } unsigned n; bool inv; int v; };
struct pt { int x, y; };
int main () { int c = 5; key k ({ c, 1 }); k.inv = false; pt p ({ 3, 4 }); printf ("%d %u %d %d\n", k.v, k.n, p.x, p.y); }
