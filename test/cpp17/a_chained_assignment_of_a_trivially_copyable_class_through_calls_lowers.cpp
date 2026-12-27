#include <cstdio>
// a chained assignment of a trivially copyable class
// (llvm InstrRefLDVTest: MInLocs[0][0] = MOutLocs[0][0] = LiveInRsp)
struct V { unsigned long long b; };
struct T { V v[2]; V &operator[](int i) { return v[i]; } };
int main() {
  T x{}, y{};
  V z{42};
  x[0] = y[1] = z;
  V w{}, u{};
  w = u = z;
  std::printf("%llu %llu %llu %llu\n", x[0].b, y[1].b, w.b, u.b);
}
