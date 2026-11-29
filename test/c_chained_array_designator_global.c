/* Chained array designators in a static initialiser: `[i][j] = v` (amdgpu's
   mmhub client-id tables), a 3-D chain, an unsized outer dimension sized by
   the highest designator, `[i].field = v`, and a chain inside a struct.
   bug-c-a-chained-array-designator-in-a-global-initialiser-is-refused.
   Expected output is gcc's. */
#include <stdio.h>
struct pt { int x, y; };
static const char *ids[][2] = {
  [0][0] = "MP0",
  [1][0] = "MP1",
  [3][1] = "UTCL2",
  [2] = { "a", "b" },
};
static int grid[3][4] = { [1][2] = 7, [2][0] = 9, 10, [0][3] = 4 };
static short cube[2][3][4] = { [1][2][3] = 5, [0][1][0] = 6, [1][0] = { 1, 2 } };
static struct pt pts[3] = { [1].y = 5, [2].x = 6, [0] = { 1, 2 } };
static struct { int tag; int m[2][2]; } box = { 3, { [1][0] = 8 } };
/* sizing an unsized outer dimension in leaf units (brace elision + chains) */
static const char *el[][2] = { [5][0] = "b", "c", "d" };
static const char *mix[][2] = { { "a" }, { "b", "c" }, "d" };
static int ia[][3] = { [1][2] = 5, [0][1] = 2 };
static int ib[][2][2] = { [2][1][0] = 4, 1 };
int main(void) {
  int loc[2][3] = { [1][1] = 11, [0][2] = 12 };
  printf("%d %s %s %s %s %s\n", (int)(sizeof ids / sizeof ids[0]), ids[0][0], ids[1][0],
         ids[3][1], ids[2][1], ids[3][0] ? "x" : "null");
  printf("%d %d %d %d %d %d\n", grid[1][2], grid[2][0], grid[2][1], grid[0][3], grid[1][1],
         loc[1][1] + loc[0][2]);
  printf("%d %d %d %d %d\n", cube[1][2][3], cube[0][1][0], cube[1][0][0], cube[1][0][1], cube[1][1][1]);
  printf("%d %d %d %d\n", pts[1].y, pts[2].x, pts[0].x + pts[0].y, pts[1].x);
  printf("%d %d %d\n", box.tag, box.m[1][0], box.m[0][1]);
  printf("%d %s %s %s %d %s %s\n", (int)(sizeof el / sizeof el[0]), el[5][0], el[5][1], el[6][0],
         (int)(sizeof mix / sizeof mix[0]), mix[1][1], mix[2][0]);
  printf("%d %d %d %d %d %d\n", (int)(sizeof ia / sizeof ia[0]), ia[1][2], ia[0][1],
         (int)(sizeof ib / sizeof ib[0]), ib[2][1][0], ib[2][1][1]);
  return 0;
}
