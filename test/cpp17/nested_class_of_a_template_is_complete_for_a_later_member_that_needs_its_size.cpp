#include <cstdio>
#include <new>
template <class T, unsigned N> struct SV {
  alignas(T) char buf[sizeof(T) * N];
  T &operator[](unsigned i) { return ((T *)buf)[i]; }
};
template <class V> struct Set {
  struct Node {
    static constexpr unsigned INVALID = ~0U;
    V Data;
    unsigned Prev;
    unsigned Next;
    Node(V d, unsigned p, unsigned n) : Data(d), Prev(p), Next(n) {}
    bool isTail() const { return Next == INVALID; }
  };
  SV<Node, 8> Dense;
  struct Fwd;
  struct Use { int k; };
  struct Fwd { Use u; long w; };
  Fwd f{{7}, 8};
  unsigned add(V v, unsigned i) { new (&Dense[i]) Node(v, i, Node::INVALID); Dense[i].Prev = 5 + i; return sizeof(Node); }
};
int main() {
  Set<unsigned> s;
  unsigned z = s.add(3, 0); s.add(4, 1);
  std::printf("%u %u %d %u %u %u %zu %d %ld\n", s.Dense[0].Data, s.Dense[0].Prev, (int)s.Dense[0].isTail(),
              s.Dense[1].Data, s.Dense[1].Prev, z, sizeof(s.Dense), s.f.u.k, s.f.w);
}
