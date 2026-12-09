// GNU statement expressions ({ ... }) in --cxx17: gcc's obstack macros
// (XOBNEW -> obstack_alloc, bitmap.cc) are statement expressions. The C
// emitter had no rule for them (node kind 74).
#include <stdio.h>
struct pool { char buf[64]; int used; };
#define POOL_ALLOC(P, N) ({ pool *p_ = (P); void *r_ = p_->buf + p_->used; p_->used += (N); r_; })
template <typename T> T twice_plus(T v) {
  return ({ T t = v * 2; t + 1; });
}
static int counter = 0;
int main() {
  pool p = {{0}, 0};
  int *a = (int *)POOL_ALLOC(&p, sizeof(int));
  int *b = (int *)POOL_ALLOC(&p, sizeof(int));
  *a = 5;
  *b = 6;
  int k = ({ int s = 0; for (int i = 1; i <= 4; i++) s += i; s; });
  ({ counter += 3; });
  int nested = ({ int x = ({ int y = 2; y * 10; }); x + 1; });
  int blk = ({ int z; { z = 9; } z; });
  printf("%d %d %d %d %ld %d %d %d\n", *a + *b, p.used, k, twice_plus(20), twice_plus(3L), counter, nested, blk);
  return 0;
}
