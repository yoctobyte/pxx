// A friend function defined in a class nested in a class template
// (`Tree<P, V>::It`'s operator== and operator!=) is a function of the
// namespace per instance of the nested class, found by argument-dependent
// lookup. pxx made the per-instance friends only for the template's own
// class, so `x != t.end ()` had no viable operator!=. llvm
// IntervalTree<...>::find_iterator (reported by frank).
#include <cstdio>
namespace nf {
template <typename P, typename V> class Tree {
public:
  class It {
    P i = 0;
  public:
    It (P i) : i (i) {}
    friend bool operator== (const It &a, const It &b) { return a.i == b.i; }
    friend bool operator!= (const It &a, const It &b) { return !(a == b); }
    friend V sum (const It &a, V extra) { return (V) a.i + extra; }
    friend Tree;
  };
  It find (P k) const { return It (k); }
  It end () const { return It (0); }
};
using UT = Tree<int, double>;
using UI = UT::It;
int run () {
  UT t;
  UI x = t.find (3);
  Tree<long, int> u;
  std::printf ("%d %d %d %.1f %d\n", (int) (x != t.end ()), (int) (t.find (0) == t.end ()), (int) (u.find (2) != u.end ()),
               sum (x, 0.5), sum (u.find (4), 1));
  return 0;
}
}
int main () { return nf::run (); }
