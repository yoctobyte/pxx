// P = D<Ts...> with D a template template parameter: D binds the template
// of A (a class template's instance), then Ts deduce from its arguments.
// pxx compared D as a template of its own, so no partial specialization
// of the form `MB<D<Ts...>>` ever matched and the primary (without the
// constructors) was taken. googlemock's MatcherBaseImpl<Derived<Ts...>>,
// which every MATCHER_P matcher derives from and inherits constructors of
// through `using full_name::MatcherBaseImpl::MatcherBaseImpl;` (llvm
// VirtualFileSystemTest; reported by frank). That qualifier, the base's
// injected name through the class's own, is no base visible from where
// it is written; it is found among the bases by its template's name.
#include <cstdio>
namespace tt {
namespace in {
template <typename D> class MB { public: int n = -1; };
template <template <typename...> class D, typename... Ts> class MB<D<Ts...>> {
public:
  MB (Ts... p) : n ((int) sizeof... (Ts) * 100 + (int) (0 + ... + p)) {}
  int n;
};
}
template <typename A, typename B> class M2 : public ::tt::in::MB<M2<A, B>> {
public:
  using M2::MB::MB;
  int get () const { return this->n; }
};
template <typename D> struct MC { int n = -1; };
template <template <typename, typename> class D, typename A, typename B> struct MC<D<A, B>> { int n = sizeof (B); };
template <typename A, typename B> struct X {};
template <typename... A> struct Z {};
template <template <typename...> class C, typename... T> int count (const C<T...> &) { return (int) sizeof... (T); }
struct DX : X<char, long> {};
int run () {
  M2<int, int> m (3, 4);
  std::printf ("%d %d %d %d\n", m.get (), in::MB<Z<int, int, int>> (1, 2, 3).n, MC<X<int, short>> ().n, MC<int> ().n);
  std::printf ("%d %d %d\n", count (Z<int, char, int, int> ()), count (X<int, int> ()), count (DX ()));
  return 0;
}
}
int main () { return tt::run (); }
