/* SPDX-License-Identifier: Zlib */
/* `(*(c ? &a.p : &b.p))->field`: the deref of a conditional whose arms are
   addresses of pointer members. pxx lost the pointed-at record and read
   every field at offset 0. gcc's current_binding_level expands to exactly
   this, so cc1plus failed in finish_function at the end of every function
   body. Exit code 42 when every read matches gcc. */
struct level { void *names; int depth; };
struct chain { struct level *bindings; };
static struct chain fc, sc;
static int have_fn;

int main (void)
{
  struct level ns = { 0, 40 }, fs = { 0, 2 };
  int r = 0;
  sc.bindings = &ns;
  fc.bindings = &fs;
  r += (*(have_fn ? &fc.bindings : &sc.bindings))->depth;              /* 40 */
  r += ((*(((_Bool) (have_fn)) ? &((fc).bindings) : &((sc).bindings))))->depth - 40;
  have_fn = 1;
  r += (*(have_fn ? &fc.bindings : &sc.bindings))->depth;              /* 2 */
  (*(have_fn ? &fc.bindings : &sc.bindings))->depth = 7;
  if (fs.depth != 7) return 1;
  return r;
}
