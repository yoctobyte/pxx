// An array of pointers to arrays as a struct member, a parameter and a
// global: the C stage refuses the spelled-out declarator T (*name[N])[M]
// for a member or a parameter, so the emitter goes through a typedef.
// gcc's ira.h: `move_table *x_ira_register_move_cost[MAX_MACHINE_MODE]`.
#include <stdio.h>
typedef unsigned short move_table[4];
struct target_ira {
  int tag;
  move_table *cost[3];
  double (*rows[2])[2];
};
static move_table t0 = {1, 2, 3, 4}, t1 = {10, 20, 30, 40};
static move_table *globals[2] = {&t0, &t1};
static int sum(move_table *tabs[2], int col) { return (*tabs[0])[col] + (*tabs[1])[col]; }
int main() {
  target_ira ti;
  ti.tag = 7;
  ti.cost[0] = &t0; ti.cost[1] = &t1; ti.cost[2] = &t0;
  double r0[2] = {0.5, 1.5}, r1[2] = {2.5, 3.5};
  ti.rows[0] = &r0; ti.rows[1] = &r1;
  printf("%d %d %d %.1f %d %d\n", ti.tag, (*ti.cost[1])[2], (*ti.cost[2])[3], (*ti.rows[1])[0] + (*ti.rows[0])[1],
         sum(globals, 1), sum(ti.cost, 3));
  return 0;
}
