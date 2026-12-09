// A built-in assignment and a prefix ++/-- are lvalues in C++ but not in C:
// binding a reference to one (libstdc++'s `_Ios_Iostate& operator|=(...)
// { return __a = __a | __b; }`, reached by <iostream>) emitted &(a = b),
// which the C stage could not lower (IR_UNSUPPORTED kind 12).
#include <stdio.h>
enum flags { F_A = 1, F_B = 2, F_C = 4 };
inline flags &operator|=(flags &a, flags b) { return a = flags(a | b); }
struct box { int v; int arr[3]; };
int &bump(int &x) { return ++x; }
int &drop(int &x) { return --x; }
int &set(int &x, int y) { return x = y; }
int calls = 0;
int &pick(box &b) { calls++; return b.v; }
int main() {
  flags f = F_A;
  (f |= F_C) |= F_B;
  int n = 5;
  bump(bump(n)) += 10;
  int m = 9;
  drop(m);
  box b = {1, {4, 5, 6}};
  int &r = (b.arr[1] = 50);
  r++;
  box *pb = &b;
  int &q = (pb->v += 6);
  q *= 2;
  int &s = set(b.arr[2], 70);
  s += 1;
  int &t = (pick(b) = 3);   // operand with a side effect: evaluated once
  t += 1;
  printf("%d %d %d %d %d %d %d %d\n", (int)f, n, m, b.arr[1], b.v, b.arr[2], calls, b.arr[0]);
  return 0;
}
