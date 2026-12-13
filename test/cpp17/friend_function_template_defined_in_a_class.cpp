// a friend function template defined inside a non-template class is a
// template: its body is analysed per instance. It is declared into the
// namespace, so its template-parameter scope is off its scope chain and
// sema analysed the pattern as plain code (llvm VersionTuple.h's
// `template <typename HasherT, endianness E> friend void addHash
// (HashBuilder<HasherT, E> &HBuilder, const VersionTuple &VT)
// { HBuilder.add (...); }`: "member access on a non-class")
#include <cstdio>
enum class endianness { little, big };
template <typename H, endianness E> class HB;
struct VT {
  int Major = 3, Minor = 4;
  template <typename H, endianness E>
  friend void addHash(HB<H, E> &B, const VT &v) { B.add(v.Major, v.Minor); }
  template <typename T> friend T scaled(const VT &v, T k) { return T(v.Major) * k; }
};
template <typename H, endianness E> class HB {
public:
  int sum = 0;
  void add(int a, int b) { sum += a * 10 + b + (E == endianness::big ? 100 : 0); }
  template <typename T> HB &addv(const T &t) { addHash(*this, t); return *this; }
};
int main() {
  HB<int, endianness::little> b; HB<char, endianness::big> c; VT v;
  b.addv(v); c.addv(v);
  std::printf("%d %d %.1f %d\n", b.sum, c.sum, scaled(v, 1.5), scaled(v, 2));
  return 0;
}
