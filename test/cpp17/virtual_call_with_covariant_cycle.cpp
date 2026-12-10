// equal to g++: a base's virtual returning a pointer to a class derived from it
// (gcc analyzer's dyn_cast_builtin_kf) left that class without a vtable, and its
// pure virtual builtin_code() was called directly
#include <stdio.h>
enum bfn { B0, B1, END_B };
struct kf { virtual ~kf () {} virtual const struct bkf *dyn () const { return 0; } };
struct bkf : public kf {
  virtual enum bfn builtin_code () const = 0;
  int decl () const { return builtin_code () < END_B ? (int) builtin_code () : -1; }
  const bkf *dyn () const final override { return this; }
};
struct k1 : public bkf { enum bfn builtin_code () const final override { return B1; } };
int main () { k1 k; const kf *p = &k; printf ("%d\n", p->dyn ()->decl ()); return 0; }
