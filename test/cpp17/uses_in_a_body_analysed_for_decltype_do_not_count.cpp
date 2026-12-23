// a function analysed inside decltype, for its deduced return type only: what
// its body names is not used, so get<-2> must not be emitted
#include <cstdio>
#include <utility>
template <int N, class T, class... A> constexpr auto get (const T &f, const A &...r) -> const auto & { static_assert (N < 1 + (int) sizeof...(A), ""); if constexpr (N == 0) return f; else return get<N - 1> (r...); }
template <class... A> struct tl {};
template <int N, class> struct gi; template <int N, class... A> struct gi<N, tl<A...>> { using type = decltype (get<N> (std::declval<A> ()...)); };
template <int N, class T> using gt = typename gi<N, T>::type;
struct SV { const char *p; unsigned long n; constexpr char operator[] (unsigned long i) const { return p[i]; } constexpr unsigned long size () const { return n; } };
struct Lit { constexpr operator SV () const { return SV { "{0}{1}{0}", 9 }; } };
template <class Args, unsigned long POS, int ID, class S> constexpr auto comp (S s);
template <class T, class Args, unsigned long E, int I, int NX, class S> constexpr auto tail (S s) { constexpr auto str = SV (s); if constexpr (E + 1 < str.size ()) return I + 10 * comp<Args, E + 1, NX> (s); else return I; }
template <class Args, unsigned long POS, int ID, class S> constexpr auto comp (S s) {
  constexpr auto str = SV (s);
  if constexpr (str[POS] == '{') {
    if constexpr (str[POS + 1] == '{') return 7;
    else if constexpr (str[POS + 1] == '}') { constexpr auto nx = ID != -1 ? ID + 1 : -1; return tail<gt<ID, Args>, Args, POS + 1, ID, nx> (s); }
    else { constexpr int ix = str[POS + 1] - '0'; return tail<gt<ix, Args>, Args, POS + 2, ix, -1> (s); }
  } else return 9;
}
int main () { printf ("%d\n", comp<tl<int, int>, 0, 0> (Lit ())); }
