// A template-id whose argument is a template template parameter (S<B> in
// `template <template <typename> class B> struct S : B<S<B>>`) is
// dependent. pxx saw only type arguments: S<B> was not substituted in the
// base, which became RC<S<B>>, while B<S> (S's injected name) in the class
// was RC<S<RC>>; the copy constructor's `: B<S> (r)` found no base of
// that type to copy. llvm IntrusiveRefCntPtrTest's SimpleRefCounted
// (reported by frank).
#include <cstdio>
#include <type_traits>
namespace td {
template <typename X> struct RC { int n = 1; };
template <template <typename> class B> struct S : B<S<B>> {
  using T1 = B<S>;
  using T2 = B<S<B>>;
  S () {}
  S (const S &r) : B<S> (r) { this->n = r.n + 1; }
  static int same () { return (int) std::is_same<T1, T2>::value * 10 + (int) std::is_base_of<T1, S>::value; }
};
int run () {
  S<RC> a;
  S<RC> b (a);
  std::printf ("%d %d\n", S<RC>::same (), b.n);
  return 0;
}
}
int main () { return td::run (); }
