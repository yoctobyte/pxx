// An integral bit-field narrower than int promotes to int whatever its
// declared type ([conv.prom]/5): `m < p.bi` with m = -1 and an unsigned
// 16-bit field is a signed compare. gcc's ipa_param_adjustments::
// get_max_base_index relies on it. A 32-bit field keeps its sign and a
// wider one its declared type.
#include <stdio.h>
enum op { A, B, C };
struct P { void *t; unsigned off; unsigned bi : 16; unsigned pi : 16; enum op o : 2; unsigned f : 1;
           unsigned w32 : 32; unsigned long w40 : 40; unsigned short s : 3;
           int below (int m) const { return m < bi; } };
int main ()
{
  P p = { 0, 0, 0, 0, A, 1, 0, 0, 2 };
  int m = -1;
  int r1 = m < p.bi;
  int r2 = (p.bi - 1) < 0;
  long r3 = p.f - 2;
  long r4 = -p.f;
  int r5 = (p.w32 - 1) > 0;
  int r6 = (p.w40 - 1) > 0;
  long r7 = p.s - 3;
  int r8 = (m < 0 ? p.bi : m) - 1;
  int r9 = p.below (-1);
  long r10 = 5;
  r10 -= p.f * 7;
  printf ("%d %d %ld %ld %d %d %ld %d %d %ld\n", r1, r2, r3, r4, r5, r6, r7, r8, r9, r10);
  return 0;
}
