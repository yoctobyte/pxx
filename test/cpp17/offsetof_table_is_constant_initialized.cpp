// A const table whose elements use offsetof is constant-initialized, so an
// object constructed earlier in static initialization already reads it.
// pxx initialized it at run time, in declaration order: gcc's cselib built
// its static value_pool from RTX_CODE_SIZE (VALUE) (rtx_code_size, whose
// RTX_HDR_SIZE is offsetof (struct rtx_def, u)) before that table was
// filled, got 8-byte elements, and pxx-built cc1 crashed in DSE at -O1.
#include <cstdio>
#include <cstddef>

struct hdr { int code; union u { long w; void *p; } u; };
struct regi { int x, y, z; };
enum code { C0, C1, C2, C3 };

extern const unsigned char t_off[], t_all[];

struct pool { int size; pool (int s) : size (s) { } };
static pool p1 (t_off[1]), p2 (t_all[2]);

#define CLASSIC_OFFSETOF(T, M) ((unsigned long) &((T *) 0)->M)
#define HWINT_P(E) ((E) == C1 || (E) == C3)

const unsigned char t_off[] = { offsetof (hdr, u), offsetof (hdr, u) + 8 };
const unsigned char t_all[] = {
  HWINT_P (C0) ? 1 : (C0) == C2 ? CLASSIC_OFFSETOF (hdr, u) + sizeof (regi) : CLASSIC_OFFSETOF (hdr, u) + 8,
  0,
  HWINT_P (C2) ? 1 : (C2) == C2 ? CLASSIC_OFFSETOF (hdr, u) + sizeof (regi) : 3 };

int main ()
{
  std::printf ("%d %d %d\n", p1.size, p2.size, (int) t_all[0]);
  return 0;
}
