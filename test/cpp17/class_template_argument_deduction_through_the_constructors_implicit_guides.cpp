// Class template argument deduction through the implicit guides, one per
// constructor ([over.match.class.deduct]): `Box (4.25)` by Box (T),
// `Rng (x + 0, x + 4)` by Rng (T *, T *) where the only explicit guide
// takes (T *, size_t) (llvm's MutableArrayRef (std::begin (x), std::end
// (x)), ArrayRefTest:414), a constructor template's own parameters
// (T (&)[N]), a defaulted class parameter, the copy candidate, and braced
// forms (`Box b {4.25};`, `Pr p {1, 2.5};`). pxx deduced through explicit
// guides only; with none, the bare name stayed unresolved.
#include <cstdio>
#include <cstddef>
namespace ci {
template <class T> struct Box { T v; Box (T x) : v (x) {} };
template <class T> struct Rng { T *b, *e; Rng (T *b_, T *e_) : b (b_), e (e_) {} Rng (T &one) : b (&one), e (&one + 1) {}
  template <std::size_t N> Rng (T (&a)[N]) : b (a), e (a + N) {} std::size_t size () const { return e - b; } };
template <class T> Rng (T *, std::size_t) -> Rng<T>;
template <class A, class B> struct Pr { A a; B b; Pr (A x, B y) : a (x), b (y) {} };
template <class T, int N = 3> struct Arr { T d[N]; Arr (T x) { for (int i = 0; i < N; ++i) d[i] = x; } };
int run () {
  int x[] = {0, 1, 2, 3};
  Box b (4.25); auto r = Rng (x + 0, x + 4); Rng r2 (x); Pr p (1, 'c'); Arr a (2L);
  Box<int> bi (3); Box bc (bi);
  std::printf ("%g %zu %zu %d %c %zu %ld %d %zu\n", b.v, r.size (), r2.size (), p.a, p.b, sizeof (a), a.d[2], bc.v, sizeof (Box (bi)));
  { Box b {4.25}; Pr p {1, 2.5}; auto q = Pr {'a', 7L}; Box c = Box {3}; std::printf ("%g %d %g %c %ld %d\n", b.v, p.a, p.b, q.a, q.b, c.v); }
  return 0;
}
}
int main () { return ci::run (); }
