// equal to g++: a block-scope function declaration names the namespace-scope
// function, also inside a function template (gcc vec.h's extern gt_ggc_mx)
#include <stdio.h>
struct A { int x; };
namespace ns { int h (int v) { return v + 1; } int use () { extern int h (int); return h (2); } }
template <class T> int f (T *p) { extern void g (T &); g (*p); return p->x; }
int k (int v) { extern int m (int); return m (v); }
void g (A &a) { a.x += 3; }
int m (int v) { return v * 2; }
int main () { A a {4}; printf ("%d %d %d\n", f (&a), k (5), ns::use ()); return 0; }
