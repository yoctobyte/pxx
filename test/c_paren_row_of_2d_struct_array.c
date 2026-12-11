/* SPDX-License-Identifier: Zlib */
/* A parenthesized ROW of a 2-D array of structs, subscripted again:
   `(q[a])[i].y`. The decayed row stepped one 8-byte slot per struct and lost
   the element record, so the field read `.x` of the wrong element. pxx's C++
   emitter writes every 2-D struct array access as `((tab)[a])[i].f`
   (cc1plus' init_operators reads ovl_op_info[2][N]). Exit code 42 when every
   read matches gcc. */
struct p { long x, y; };
struct p q[2][2] = { { {1, 2}, {3, 4} }, { {5, 6}, {7, 8} } };
struct t { char c; short s; long l; } r[2][3] = {
  { {1, 10, 100}, {2, 20, 200}, {3, 30, 300} },
  { {4, 40, 400}, {5, 50, 500}, {6, 60, 600} } };

int main (void)
{
  long s = 0;
  int a, i;
  for (a = 0; a < 2; a++)
    for (i = 0; i < 2; i++)
      s += (q[a])[i].y * 10 + ((q[a]))[i].x;     /* 21 43 65 87 */
  if (s != 216) return 1;
  if ((q[1] + 1)->y != 8) return 2;
  if ((*(q[1] + 1)).x != 7) return 3;
  if ((r[1])[2].l != 600 || (r[1])[1].s != 50 || (r[0])[2].c != 3) return 4;
  return 42;
}
