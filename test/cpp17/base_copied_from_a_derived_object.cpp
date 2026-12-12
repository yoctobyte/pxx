// A base initialised from an object of the derived class, `D (D &&t) : B (t)`,
// takes B's implicit copy constructor (const B & binds the derived object),
// also when B declares constructors of its own. pxx took the implicit copy
// only for an argument of exactly B, so with a user constructor present it
// tried those alone: "no viable function for a call to `B`".
// libstdc++'s _Hashtable move constructor does `: __hashtable_base (__ht)`,
// so moving any std::unordered_map failed (ninja's missing_deps.cc).
#include <stdio.h>
#include <unordered_map>
#include <utility>

struct B { int s = 3; B () = default; B (int x) : s (x) {} };
struct D : B {
  int n = 0;
  D (int x) : B (x) {}
  D (D &&t) : B (t), n (t.n + 1) {}
  D (const D &t) : B (t), n (t.n + 2) {}
};
template <typename K> struct TB { K k {}; TB () = default; TB (K x) : k (x) {} };
template <typename K> struct TD : private TB<K> {
  using base = TB<K>;
  TD (K x) : base (x) {}
  TD (TD &&t) : base (t) {}
  K get () const { return this->k; }
};

int main ()
{
  D a (5);
  D b (static_cast<D &&> (a));
  D c (b);
  B e = c;
  B f (c);
  TD<long> g (9);
  TD<long> h (static_cast<TD<long> &&> (g));
  std::unordered_map<int, bool> m1;
  m1[1] = true;
  m1[7] = false;
  std::unordered_map<int, bool> m2 (std::move (m1));
  std::unordered_map<int, std::unordered_map<int, bool> > mm;
  mm[1] = std::move (m2);
  printf ("%d %d %d %d %d %ld %d %d\n", b.s, b.n, c.n, e.s, f.s, h.get (), (int) mm[1].size (), (int) mm[1][1]);
  return 0;
}
