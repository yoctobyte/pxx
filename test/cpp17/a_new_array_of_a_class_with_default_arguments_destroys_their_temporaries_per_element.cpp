// new E[n], a local E[3] and a member E[2] each build their elements with
// E's default arguments: the P () temporary of each is destroyed once per
// element, in the code that builds the element (llvm
// InterleavedLoadCombinePass's `new ElementInfo[n]` named an undeclared t0)
#include <cstdio>
static int live = 0, made = 0;
struct P {
  int v = 0;
  P() { ++live; ++made; }
  P(const P &o) : v(o.v) { ++live; }
  ~P() { --live; }
};
struct E {
  P ofs;
  int *li;
  E(P off = P(), int *l = nullptr) : ofs(off), li(l) {}
};
struct V {
  E *ei;
  V(unsigned n) { ei = new E[n]; }
  ~V() { delete[] ei; }
};
struct H { E two[2]; };
int main() {
  {
    V v(3);
    if (live != 3) { printf("new[]: live %d\n", live); return 1; }
  }
  if (live != 0) return 2;
  {
    E loc[3];
    if (live != 3) { printf("local: live %d\n", live); return 3; }
  }
  {
    H h;
    if (live != 2) { printf("member: live %d\n", live); return 4; }
  }
  printf("made %d live %d\n", made, live);
  return live == 0 && made == 8 ? 0 : 5;
}
