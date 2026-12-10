// Member calls through a header struct's field whose type is a class
// template specialization with a defaulted argument through a partial
// specialization, `hmap<tree, tree> *decls`, named nowhere in the main file.
// In gcc's headers such a field (gimple-ssa.h decls_to_pointers) kept its
// uninstantiated specialization type, and emit-rtl.cc's `->get` on it was
// "member access on a non-class"; member access now instantiates a
// field's type as a variable's use does. This smaller file gets the
// class at parse time, so it covers the path, not the original trigger.
#include <stdio.h>
#include "header_field_specialization_member_call.h"
static tree key (long i) { return (tree) (i * 8); }
int lookups (fn *f) { f->df->decls->put (key (3), key (30)); f->df->decls->put (key (5), key (50)); tree *p = f->df->decls->get (key (5)); return (int) ((long) *p / 8) + 100 * f->df->decls->n + 1000 * (f->df->decls->get (key (4)) == 0); }
int main () { fn f = { make_gdf () }; printf ("%d\n", lookups (&f)); }
