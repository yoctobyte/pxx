// An enumeration with a fixed underlying type promotes to that type
// ([conv.prom]/4), one without a fixed type to a type wide enough for its
// values: fmt's enum : ullong { is_unpacked_bit = 1ULL << 63 } promoted
// to int and lost the bit, so basic_format_args read as packed.
#include <cstdio>
using ullong = unsigned long long;
enum : ullong { bit = 1ULL << 63 };
enum : ullong { hb = 1ULL << 40 };
struct A { ullong d; A (int c, bool n) : d (bit | (unsigned) c | (n ? 1ULL << 62 : 0)) {} bool packed () const { return (d & bit) == 0; } };
enum wide { w0, w1 = 0x100000000LL };
int main () {
  std::printf ("%d %d\n", (int) sizeof (w1 + 0), (int) ((w1 | 1) > 0x100000000LL));
  A a (3, false);
  ullong x = bit;
  std::printf ("%llx %llx %d %llx %d %d\n", a.d, x, (int) a.packed (), (ullong) hb, (int) sizeof (bit), (int) (bit > 0));
}
