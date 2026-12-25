// The strictest of several alignment-specifiers applies, and alignas (Ts...)
// gives one per element of the pack ([dcl.align]/5). pxx kept the last
// one alone and read the pack as one type: alignof (AU2<Big[4], char>) was
// 1, a silently wrong layout.
#include <cstdio>
template <typename T, typename... Ts> struct AU2 { alignas(T) alignas(Ts...) char buffer[8]; };
template <typename... Ts> struct AP { alignas(Ts...) char b[4]; };
template <class T> struct Two { alignas(16) alignas(T) char b; };
struct Big { long a[5]; };
struct Rep { int *p; unsigned n; };
struct L { alignas(4) alignas(16) alignas(8) int x; };
struct H { char c; AU2<char, Rep> u; };
int main() {
  std::printf("%zu %zu %zu | %zu %zu | %zu %zu | %zu %zu\n", alignof(AU2<char, Rep>), alignof(AU2<Big[4], char>),
              alignof(AU2<char, char, short>), alignof(AP<char, double, short>), sizeof(AP<char, double, short>),
              alignof(Two<char>), alignof(L), sizeof(H), alignof(H));
}
