// Linkage of what headers define: a function template instance, a
// namespace-scope const/constexpr, a static member the class only declares.
// The first two were exported from every object that used them and the
// third was a tentative definition in each, so cc1's link had 11918
// multiple definitions. An explicit specialization stays exported. This
// file checks the program still runs; the cross-object part is checked by
// linking gcc's cc1 and generators.
#include <stdio.h>
template <typename T> void fin (void *p) { *(T *) p += 1; }
template <typename T> int twice (T x);
template <> int twice<int> (int x);
const int LIM = 7; constexpr int CX = 8;
struct B { static int crash; static int *ptr; };
template <> int twice<int> (int x) { return 2 * x; }
int B::crash = 5;
int a () { int v = 1; void (*f) (void *) = fin<int>; f (&v); return v + twice (3) + LIM + B::crash; }
int main () { int v = 10; void (*f) (void *) = fin<int>; f (&v); printf ("%d %d %d %d\n", v, a (), twice (5), LIM + CX + B::crash); return 0; }
