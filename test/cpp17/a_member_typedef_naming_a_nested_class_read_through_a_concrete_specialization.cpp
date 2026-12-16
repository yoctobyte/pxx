// `typedef std::pair<unsigned, NodeSubset> NodeType;` and `typedef S *SP;`
// beside the nested class in a class template, read from outside as
// `Graph<4>::NodeType`: the parser took the pattern's typedef as it stood,
// naming the pattern's nested class, not Graph<4>'s own. Graph<4>::NodeType
// * was then another type than &g.Nodes[1] and push_back had no viable
// overload (llvm SCCIteratorTest's TestGraph; reduced by frank).
#include <cstdio>
#include <type_traits>
#include <utility>
#include <vector>
namespace tnp {
template <class A, class B> struct P { A a; B b; };
template <class B> struct Q { B b; };
template <unsigned N> struct G {
  struct S { int e; };
  enum K { k0, k1 };
  typedef S *SP;
  typedef Q<S> NQ;
  typedef P<unsigned, S> NT;
  typedef std::pair<unsigned, S> NodeType;
  typedef K (*KF) (S &);
  NT Nodes[N];
  NodeType Pairs[N];
  NQ q;
};
int run () {
  G<4> g;
  std::vector<G<4>::NodeType *> v;
  v.push_back (&g.Pairs[1]);
  v.push_back (&g.Pairs[3]);
  std::printf ("%d %d %d %d %d %d %d\n", (int) std::is_same<G<4>::SP, G<4>::S *>::value, (int) std::is_same<G<4>::NQ, Q<G<4>::S>>::value,
               (int) std::is_same<G<4>::NT, P<unsigned, G<4>::S>>::value, (int) std::is_same<G<4>::NT *, decltype (&g.Nodes[1])>::value,
               (int) std::is_same<G<4>::KF, G<4>::K (*) (G<4>::S &)>::value, (int) v.size (), (int) (v[1] - v[0]));
  return 0;
}
}
int main () { return tnp::run (); }
