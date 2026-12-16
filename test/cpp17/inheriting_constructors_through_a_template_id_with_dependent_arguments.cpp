// `using R<A<T>, T *, T>::R;`: the qualifier is a template-id with
// dependent arguments, so the name repeating it names R's constructors.
// pxx compared the name with the token before `::`, the closing `>`, and
// declared a using of a member R; that hid the template R, and the
// mem-initializer `: R<A<T>, T *, T> (d, s, n)` was "expected a member or
// base to initialize". llvm IndexedAccessorTest's
// ArrayIndexedAccessorRange (reported by frank).
#include <cstdio>
namespace ll {
template <typename D, typename B, typename T> class R {
public:
  R (B b, long s, long n) : b (b), s (s), n (n) {}
  R (B b) : b (b), s (0), n (-1) {}
  B b; long s, n;
};
template <typename X> struct W { W (X x) : x (x) {} X x; };
}
using namespace ll;
namespace {
template <typename T> struct A : public R<A<T>, T *, T> {
  A (T *d, long s, long n) : R<A<T>, T *, T> (d, s, n) {}
  using R<A<T>, T *, T>::R;
};
template <typename T> struct V : W<W<T>> { using W<W<T>>::W; };
}
int run () {
  int x[3] = {1, 2, 3};
  A<int> a (x, 1, 2);
  A<int> b (x + 2);
  V<int> v (W<int> (9));
  std::printf ("%d %ld %d %ld %d\n", a.b[1], a.n, *b.b, b.n, v.x.x);
  return 0;
}
int main () { return run (); }
