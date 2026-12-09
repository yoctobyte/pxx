// Bodies instantiated from templates: a class declared inside the body
// gets the instance's arguments, if constexpr drops the branch not taken,
// and a constexpr member called in a constant expression is instantiated
// on demand. Reduced from libstdc++ (vector's _Guard_elts,
// basic_string::_M_construct's _Guard).
#include <stdio.h>

template <class T> struct V {
  int fi(T *p) { struct G { int a; G(int x) : a(x) {} }; G g(*p); return g.a; }
  int ft(T *p) { struct G { T *a; G(T *x) : a(x) {} }; G g(p); return *g.a; }
  template <class It> int guarded(It b) {
    struct Guard {
      explicit Guard(V *s) : g(s) {}
      ~Guard() { if (g) g->n = 0; }
      V *g;
    } guard(this);
    guard.g = 0;
    return n + (int)*b;
  }
  int n = 1;
};

// out of line, as basic_string::_M_construct: the local class's mangled
// name is scoped by the member template's own function
template <class C> struct W {
  int n = 2;
  template <class It> int mc(It b);
};
template <class C> template <class It> int W<C>::mc(It b) {
  struct G { explicit G(W *s) : g(s) {} ~G() { if (g) g->n = 0; } W *g; } guard(this);
  guard.g = 0;
  return n + (int)*b;
}

struct NoNope { int v = 7; };

template <class T> int pick(T x) {
  if constexpr (sizeof(T) == 1)
    return x.nope();      // ill-formed for char: must not be analysed
  else
    return x.v;
}

template <class T> struct Sz { static constexpr int get() { return (int)sizeof(T); } };

template <class T> int cx() {
  if constexpr (Sz<T>::get() == 4) return 1; else return 2;
}

int main() {
  V<int> v;
  int x = 4;
  NoNope nn;
  W<char> w;
  printf("%d %d %d\n", v.fi(&x), v.ft(&x), v.guarded(&x));
  printf("%d %d %d %d\n", w.mc(&x), pick(nn), cx<int>(), cx<double>());
  return 0;
}
