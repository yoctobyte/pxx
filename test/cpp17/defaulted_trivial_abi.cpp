// A copy/move constructor or destructor defaulted on its first declaration
// is trivial when the bases and members are, so the class is returned in
// registers as g++ does (std::pair<bool, size_t> from libstdc++.so's
// _Prime_rehash_policy::_M_need_rehash came back through a hidden pointer
// the library never wrote: unordered_map divided by a bucket count of 0).
// A default member initializer may name another member (&_M_single_bucket).
#include <stdio.h>
#include <unordered_map>
#include <utility>

static int dtors = 0;
struct Noisy { int v; ~Noisy () { dtors++; } };
struct HoldsNoisy { Noisy n{1}; ~HoldsNoisy () = default; };
struct Base { virtual ~Base () = default; virtual int f () { return 1; } };
struct Derived : Base { Noisy n{2}; int f () override { return 2; } };
struct Plain { int a; long b; Plain () = default; Plain (const Plain &) = default; ~Plain () = default; };
struct SelfRef { int *p = &x; int x = 4; int y = x + 1; };

static Plain mk (int a) { Plain p; p.a = a; p.b = 2L * a; return p; }
static std::pair<bool, unsigned long> pr (bool f, unsigned long s) { return {f, s}; }

int main () {
  std::__detail::_Prime_rehash_policy pol;
  std::pair<bool, std::size_t> r = pol._M_need_rehash (1, 0, 1);
  printf ("%d %zu\n", (int) r.first, r.second);
  std::unordered_map<int, int> m;
  for (int i = 0; i < 20; i++) m[i + 0] = i * i;
  m[3] += 1;  // prvalue keys: operator[](const key_type &) is a separate gap
  printf ("%zu %d %d\n", m.size (), m[3], m[19]);
  { HoldsNoisy h; }
  printf ("dtors %d\n", dtors);
  { Base *b = new Derived; printf ("f %d\n", b->f ()); delete b; }
  printf ("dtors %d\n", dtors);
  Plain p = mk (21);
  std::pair<bool, unsigned long> q = pr (true, 77);
  SelfRef s;
  printf ("%d %ld %d %lu %d %d %d\n", p.a, p.b, (int) q.first, q.second, *s.p, s.y, (int) (s.p == &s.x));
  return 0;
}
