// A constexpr object is const ([dcl.constexpr]/9), to decltype and to
// overloading; `constexpr auto` deduces a const type, also for a static
// member of a class template instance, whose initializer is instantiated
// on use (it stayed `auto`).
#include <cstdio>
#include <type_traits>
struct Q { static constexpr char c = 'a'; static constexpr auto v = 'b'; static const int i = 3; };
template <int N> struct T { static constexpr char c = 'a'; };
template <auto N> struct K { static constexpr auto v = N; };
template <class U> struct K4 { static constexpr auto v = U (1); };
int g (char &) { return 1; }
int g (const char &) { return 2; }
constexpr int lc = 5;
constexpr const char *nm = "nm";
int main () {
  constexpr auto la = 7;
  std::printf ("%d %d %d %d %d %d\n", (int) std::is_same<decltype (Q::c), const char>::value,
               (int) std::is_same<decltype (Q::v), const char>::value, (int) std::is_same<decltype (Q::i), const int>::value,
               (int) std::is_same<decltype (T<1>::c), const char>::value, (int) std::is_same<decltype (K<'x'>::v), const char>::value,
               (int) std::is_same<decltype (K4<long>::v), const long>::value);
  std::printf ("%d %d %d %d %d %s %d\n", g (Q::c), (int) std::is_same<decltype (lc), const int>::value,
               (int) std::is_same<decltype (la), const int>::value, (int) std::is_same<decltype (nm), const char *const>::value,
               Q::c + lc + la, nm, K<'x'>::v + (int) K4<long>::v);
  return 0;
}
