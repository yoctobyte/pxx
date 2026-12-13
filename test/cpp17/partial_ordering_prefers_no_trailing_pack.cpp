// [temp.deduct.partial]/11: two function templates otherwise tied, the one
// without a trailing function parameter pack is more specialized. llvm's
// cl::apply recursion, `apply (O *, const Mod &, const Mods &...)` beside
// `apply (O *, const Mod &)`, was ambiguous once one modifier was left
// (CommandLine.h:1317, every cl::opt).
#include <stdio.h>
namespace cl {
struct Opt { int o = 0; };
template <class M> struct app { static void opt (const M &m, Opt &o) { o.o = o.o * 10 + m; } };
template <class O, class Mod, class... Mods> void apply (O *o, const Mod &M, const Mods &... Ms) {
  app<Mod>::opt (M, *o);
  apply (o, Ms...);
}
template <class O, class Mod> void apply (O *o, const Mod &M) { app<Mod>::opt (M, *o); }
}
template <class T, class... R> int pick (T, R...) { return 1; }
template <class T> int pick (T) { return 2; }
template <class... R> int any (R...) { return 3; }
int any () { return 4; }
int main () {
  cl::Opt o;
  cl::apply (&o, 1);
  cl::apply (&o, 2, 3, 4);
  printf ("%d %d %d %d %d\n", o.o, pick (1), pick (1, 2), any (), any (1));
}
