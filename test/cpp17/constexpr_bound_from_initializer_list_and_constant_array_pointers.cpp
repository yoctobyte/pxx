#include <algorithm>
#include <cstdio>
#include <initializer_list>
constexpr int loopmax(const int *b, const int *e) { int m = *b; for (; b != e; ++b) if (*b > m) m = *b; return m; }
constexpr int arr[] = {3, 9, 4};
constexpr int ilsize(std::initializer_list<int> l) { return (int)l.size(); }
constexpr int ilfirst(std::initializer_list<int> l) { return *l.begin(); }
constexpr int ilmax(std::initializer_list<int> l) { return loopmax(l.begin(), l.end()); }
struct S1 { char a[loopmax(arr, arr + 3)]; };
struct S2 { char a[ilsize({1, 2, 3, 4})]; };
struct S3 { char a[ilfirst({5, 6})]; };
struct S4 { char a[ilmax({2, 7, 1})]; };
struct S5 { char a[*std::max_element(arr, arr + 3)]; };
struct S6 { char a[std::max({2, 11, 3})]; };
struct S7 { char a[std::max(2, 12)]; };
int main() {
  std::printf("%zu\n", sizeof(S6) + sizeof(S2));
}
template <typename T, typename... Ts> struct ACU {
  char buffer[std::max({sizeof(T), sizeof(Ts)...})];
};
struct P { unsigned a, b; };
struct LR { P *p; unsigned n; };
template <int N> struct W { static constexpr int v = N; };
struct Holder { ACU<P[4], LR> storage; int after; };
int tail() {
  Holder h; h.after = 77;
  for (unsigned i = 0; i < sizeof(h.storage.buffer); ++i) h.storage.buffer[i] = 1;
  std::printf("%zu %zu %d %d\n", sizeof(ACU<P[4], LR>), sizeof(Holder), h.after, W<std::max({2, 11, 3})>::v);
  return 0;
}
int dummy = tail();
