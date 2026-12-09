#include <stdio.h>
#include <sys/time.h>
#include <sys/timex.h>
// unnamed bit-fields (glibc struct timex: int :32;) and aggregate
// initialization of a class whose C layout holds padding members: the
// positional C initializer filled the padding (now designated)
struct P { int a : 3; int : 5; int b : 4; int : 0; int c; int : 32; };
struct G { char k; int : 0; short s; long l; };
P gp = {4, 5, 6};
struct Q { P p; G g; };
int main() {
  P p = {1, 2, 3}; P q{}; struct timex t{};
  G g = {7, 8, 9};
  Q nq = {{1, 1, 2}, {3, 4, 5}};
  printf("%d %d %d %d %zu %zu %d\n", p.a, p.b, p.c, q.c, sizeof(P), sizeof(struct timex), (int)t.modes);
  printf("%d %d %ld %d %d %d %ld\n", g.k, g.s, g.l, gp.c, nq.p.c, nq.g.s, nq.g.l);
  return 0;
}
