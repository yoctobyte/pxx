// Every unnamed namespace block of a scope reopens that scope's one unnamed
// namespace ([namespace.unnamed]). pxx made a new namespace per block, so a
// class declared in one block and defined in the next was two classes:
// llvm Timer.cpp's `static Name2PairMap &namedGroupedTimers();` and its
// definition became two overloads and the call was ambiguous.
#include <stdio.h>
namespace { class M; int count (); }
static M *f ();
namespace { class M { public: int v = 7; }; }
static M *f () { static M m; return &m; }
namespace { int count () { return 3; } }
namespace q {
namespace { struct N; }
N *g ();
namespace { struct N { int w = 11; }; }
N *g () { static N n; return &n; }
}
int main () { printf ("%d %d %d\n", f ()->v, count (), q::g ()->w); }
