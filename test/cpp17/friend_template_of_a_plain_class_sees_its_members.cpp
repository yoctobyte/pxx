#include <cstdio>
template <typename T, int E> struct HB { T v; };
class M {
  static constexpr unsigned kN = 2;
  unsigned long a[kN]{};
public:
  M(unsigned long x) : a{x, x + 1} {}
  template <typename T, int E>
  friend unsigned long addHash(HB<T, E> &h, const M &m) { return m.a[0] + m.a[kN - 1] + h.v; }
};
int main() { HB<int, 1> h{3}; M m(10); std::printf("%lu\n", addHash(h, m)); return 0; }
