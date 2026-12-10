// An lvalue conditional or comma assigned to, or incremented: C has no
// such lvalue, so `(c ? a.x : b.y) = v` did not lower (gcc SET_DECL_PT_UID,
// tree-ssa-structalias: IR_UNSUPPORTED kind 67). Through the address.
#include <stdio.h>
struct D { unsigned uid; unsigned pt_uid; };
#define PT_UID(d) ((d)->pt_uid == -1u ? (d)->uid : (d)->pt_uid)
#define SET_PT_UID(d, v) (PT_UID (d) = (v))
static int calls = 0;
static D *get (D *d) { calls++; return d; }
int main () {
  D a = { 5, -1u }, b = { 7, 9 };
  SET_PT_UID (&a, 11);
  SET_PT_UID (&b, 12);
  int x = 1, y = 2, k = 0;
  (k ? x : y) += 10;
  ++(k ? x : y);
  (k++, x) = 40;
  (get (&b)->uid > 0 ? a.uid : b.uid)--;
  printf ("%u %u %u %u %d %d %d %d\n", a.uid, a.pt_uid, b.uid, b.pt_uid, x, y, k, calls);
  return 0;
}
