// A partial specialization matched while a function template body is
// instantiated deduces its own parameters: f<T>'s T (depth 0, index 0) was
// taken for the spec's It, is_bii<It> folded to is_bii<float>, and
// A<bi<float>> took the primary (fmt is_buffer_appender, get_buffer).
#include <cstdio>
#include <type_traits>
template <typename C> struct bi { };
template <typename It> struct is_bii : std::false_type {};
template <typename C> struct is_bii<bi<C>> : std::true_type {};
template <typename It, typename E = std::true_type> struct A : std::false_type {};
template <typename It> struct A<It, std::integral_constant<bool, is_bii<It>::value>> : std::true_type {};
template <typename T, typename It> int f1 (T, It) { return A<It>::value; }
template <typename T, typename It> int f2 (It) { return A<It>::value; }
template <typename T, typename It> int f3 (It) { return A<bi<T>>::value; }
template <typename T> int f4 () { return A<bi<T>>::value; }
int main () { std::printf ("%d %d %d %d\n", f1 (1, bi<int> ()), f2<char> (bi<short> ()), f3<long> (1), f4<float> ()); }
