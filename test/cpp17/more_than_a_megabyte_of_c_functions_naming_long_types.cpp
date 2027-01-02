// More than 1 MB of C functions, each naming one long type many times: the
// emitter's output is spilled in pieces and joined (CxgSpillAll), and the
// C lexer shares the pool text of each long identifier (CLexIdFind).
#include <cstdio>
#include <tuple>
template <int> struct Tag {};
using Long = std::tuple<Tag<1>, Tag<2>, Tag<3>, Tag<4>, Tag<5>, Tag<6>, Tag<7>, Tag<8>,
                        Tag<9>, Tag<10>, Tag<11>, Tag<12>, Tag<13>, Tag<14>, Tag<15>, Tag<16>>;
template <int N, class T> struct Step {
  static unsigned long run(unsigned long acc, const T &t) {
    return Step<N - 1, T>::run(acc * 31 + N + sizeof(t), t) ^ (acc >> 3);
  }
};
template <class T> struct Step<0, T> {
  static unsigned long run(unsigned long acc, const T &) { return acc; }
};
template <int K> struct Kind {};
int main() {
  Long l;
  unsigned long a = Step<700, std::tuple<Long, Kind<1>>>::run(1, {l, {}});
  unsigned long b = Step<700, std::tuple<Long, Kind<2>>>::run(2, {l, {}});
  unsigned long c = Step<700, std::tuple<Long, Kind<3>>>::run(3, {l, {}});
  std::printf("%lu %lu %lu\n", a % 1000003, b % 1000003, c % 1000003);
}
