// A name before :: finds the class even when a variable of the same name
// hides it for ordinary lookup (`extern struct lang_hooks lang_hooks;` then
// `lang_hooks::PT_begin_pragma`, gcc c-ppoutput); and `friend class X;`
// with no X yet declares X in the enclosing namespace, so the X defined there
// later is the same class (gcc gimple-array-bounds).
#include <stdio.h>
struct lh { enum { PT_a = 1, PT_b = 2 }; int (*pp) (int); };
static int twice (int x) { return 2 * x; }
struct lh lh = { twice };
class abc { friend class walker; public: int v = 7; void check (); };
class walker { public: walker (abc *c) : c (c) { } int get () { return c->v; } private: abc *c; };
void abc::check () { walker w (this); printf ("%d\n", w.get ()); }
int main () { unsigned f = lh.pp (3); if (f & lh::PT_b) printf ("%u %d\n", f, (int) lh::PT_a); abc a; a.check (); }
