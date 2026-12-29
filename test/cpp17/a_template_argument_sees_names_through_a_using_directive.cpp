#include <cstdio>
#include <string>
#include <type_traits>
#include <vector>
namespace s {
  template <class T> inline constexpr int v = sizeof(T);
  template <class T> struct ia { static constexpr bool value = false; };
  template <> struct ia<int> { static constexpr bool value = true; };
  template <class T> inline constexpr bool ia_v = ia<T>::value;
  constexpr int N = 5; enum { E = 6 }; constexpr int f(int x) { return x * 2; }
  template <class T> constexpr int g() { return sizeof(T) + 1; }
  namespace deep { constexpr int M = 9; template <class T> inline constexpr bool dv = sizeof(T) == 8; } using namespace deep;
}
template <int B> struct Q { static constexpr int r = B; };
using namespace s;
template <class T> struct R { static constexpr int a = Q<v<T>>::r, b = Q<!ia_v<T>>::r, c = Q<N + (int)sizeof(T)>::r, d = Q<E * (int)sizeof(T)>::r, e = Q<M - (int)sizeof(T)>::r, f1 = Q<dv<T> ? 1 : 2>::r; typedef Q<v<T>> q; };
template <class T> int fn() { return Q<f(sizeof(T))>::r * 100 + Q<g<T>()>::r; }
template <class T> int blk() { using namespace s::deep; return Q<dv<T>>::r + Q<M>::r; }
using namespace std;
template <class T, enable_if_t<is_arithmetic_v<T>, int> = 0> int kd(T) { return 1; }
template <class T, enable_if_t<!is_arithmetic_v<T>, int> = 0> int kd(const T &) { return 2; }
template <class T> enable_if_t<is_integral_v<T> && !is_same_v<T, bool>, int> ret(T) { return 3; }
template <class T> enable_if_t<is_floating_point_v<T> || is_same_v<T, bool>, int> ret(T) { return 4; }
template <class T, bool = is_pointer_v<T>> struct Sel { static int w() { return 5; } }; template <class T> struct Sel<T, true> { static int w() { return 6; } };
template <class T> conditional_t<is_const_v<T>, char, long> cond(T &);
struct M2 { template <class U, class = enable_if_t<!is_same_v<decay_t<U>, M2>>> M2(U &&) { k = 1; } M2(const M2 &) { k = 2; } M2() {} int k = 0; };
int main() {
  printf("%d %d | %d %d | %d %d | %d %d | %d %d | %d %d | %d\n", R<int>::a, R<double>::a, R<int>::b, R<double>::b, R<int>::c, R<char>::c, R<int>::d, R<char>::d, R<int>::e, R<char>::e, R<int>::f1, R<double>::f1, R<double>::q::r);
  printf("%d %d %d %d\n", fn<int>(), fn<char>(), blk<int>(), blk<double>()); printf("%d%d%d%d\n", kd(1), kd(2.5), kd(string("s")), kd(vector<int>())); printf("%d%d%d\n", ret(1), ret(2.f), ret(true));
  int i = 0; const int ci = 0; printf("%d%d %zu %zu\n", Sel<int>::w(), Sel<int *>::w(), sizeof(cond(i)), sizeof(cond(ci))); M2 a, b(a), c(7); const M2 d; M2 e(d); printf("%d%d%d\n", b.k, c.k, e.k);
}
