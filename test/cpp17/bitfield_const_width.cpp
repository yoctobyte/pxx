// A bit-field whose width is a constant variable, not a literal (gcc's
// ira-int.h: `unsigned int crossed_calls_abis : NUM_ABI_IDS;` with
// `const size_t NUM_ABI_IDS = 8;`). The field was left out of the struct.
#include <stdio.h>
const unsigned long NUM_IDS = 8;
constexpr int W = 3;
enum { EW = 5 };
struct alloc {
  signed int hard_regno : 16;
  unsigned int abis : NUM_IDS;
  unsigned int small : W;
  unsigned int e : EW + 1;
  unsigned int flag : 1;
};
template <int N> struct tb { unsigned v : N; unsigned w : N * 2; };
int main() {
  alloc a;
  a.hard_regno = -3; a.abis = 0xff; a.small = 5; a.e = 40; a.flag = 1;
  a.abis += 1;   // wraps at 8 bits
  tb<4> t; t.v = 17; t.w = 200;
  printf("%d %u %u %u %u %u %u %d\n", a.hard_regno, a.abis, a.small, a.e, a.flag, t.v, t.w, (int)sizeof(alloc));
  return 0;
}
