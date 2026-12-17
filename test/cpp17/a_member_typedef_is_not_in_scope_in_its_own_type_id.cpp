// A member typedef is not in scope in its own type-id: `using reference =
// typename scc::reference;` names the base's reference. Found as itself, with
// no type yet, `*s` had none, and binding it to `const std::vector<int *> &`
// found no viable vector (llvm's scc_iterator over iterator_facade_base,
// SCCIteratorTest).
#include <cstdio>
#include <vector>
template <typename D, typename T, typename R = T &> struct facade { using reference = R; };
template <class G> struct GT { typedef G *NodeRef; };
template <class G, class Tr = GT<G>>
struct scc : facade<scc<G, Tr>, const std::vector<typename Tr::NodeRef>> {
  using reference = typename scc::reference;
  std::vector<typename Tr::NodeRef> cur;
  reference operator* () const { return cur; }
};
int main () {
  int x = 5;
  scc<int> s; s.cur.push_back (&x);
  const std::vector<int *> &v = *s;
  std::printf ("%d %d\n", (int) v.size (), *v[0]);
}
