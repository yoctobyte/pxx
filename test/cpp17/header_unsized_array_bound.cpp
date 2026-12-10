// An array of unknown bound declared in a header, `T a[] = {...}`, has the
// bound of its initializer at its first use: sema analyses a header's
// variable only when a use is drained, and `T (&)[N]` could not deduce N
// from the incomplete T[] (gcc c-lang.cc, `{ c_objc_attribute_table }` to an
// array_slice in the lang_hooks initializer).
#include <stdio.h>
#include <stddef.h>
#include "header_unsized_array_bound.h"
template <typename T> struct slice { T *b; unsigned n;
  template <size_t N> slice (T (&a)[N]) : b (a), n (N) {} };
struct hooks { int x; slice<const spec *const> t; };
struct hooks h = { 7, { spec_table } };
int main () { slice<const char> g (greeting); printf ("%d %u %d %u %c\n", h.x, h.t.n, h.t.b[2]->k, g.n, g.b[1]); }
