// An enumerator and a class of the same name in one scope: the class name
// is hidden ([basic.scope.hiding]/2), whichever is declared first, and
// the plain name is the enumerator (gcc i386 x86-tune-costs.h
// `{6, loop, false}`: enum stringop_alg's loop, then cfgloop.h's class loop).
#include <stdio.h>
enum alg { libcall, loop, unrolled_loop };
class loop { public: int depth; };
struct strategy { int max; enum alg a; bool noalign; };
static strategy table[2] = { {6, loop, false}, {-1, unrolled_loop, true} };
class unrolled_loop;
int depth_of (class loop *l) { return l->depth; }
int main () { class loop l; l.depth = 3; alg a = loop; printf ("%d %d %d %d\n", table[0].a, table[1].a, depth_of (&l), a == loop); return 0; }
