// 0x8000000000000000 does not fit long: it is unsigned long. pxx spelled
// the value 2^63 as the signed (-9223372036854775807LL - 1) whatever its
// type, so double{0x8000000000000000} was negative (llvm JSONTest.Integers).
#include <cstdio>
volatile unsigned long vu = 0x8000000000000000;
int main() {
  double r = vu;
  double a = double{0x8000000000000000};
  double b = (double)0x8000000000000000;
  double c = 0x8000000000000000;
  auto d = 0x8000000000000000;
  double e = double(0xFFFFFFFFFFFFFFFF);
  double f = 1.5 * double{0x8000000000000000};
  unsigned long long g = 9223372036854775808ULL;
  long long h = -9223372036854775807LL - 1;
  std::printf("%g %g %g %g %d %g %g %d %d\n", r, a, b, c, (int)sizeof(d) + (d > 0 ? 100 : 0), e, f,
              g > 0, h < 0);
}
