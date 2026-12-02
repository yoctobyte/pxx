/* __builtin_constant_p of a RUN-TIME operand inside a constant expression is
   0, as gcc says, and the operand is skipped: nouveau's PUSH_ASSERT is
   static_assert(__builtin_choose_expr(__builtin_constant_p(a), (a), 1)).
   bug-c-builtin-constant-p-of-a-run-time-operand-in-a-constant-expression-is-refused.
   Expected output is gcc's. */
#include <stdio.h>
struct push { unsigned *cur, *bgn, *end; };
#define PUSH_ASSERT(a, b) do { _Static_assert(__builtin_choose_expr(__builtin_constant_p(a), (a), 1), b); } while (0)
static int f(struct push *_p, int n) {
  PUSH_ASSERT(_p->cur - _p->bgn >= 0, "room");
  PUSH_ASSERT(n < 8, "n");
  PUSH_ASSERT(4 < 8, "const");
  enum { A = __builtin_constant_p(_p->end[1]), B = __builtin_constant_p(3 * 4), C = __builtin_choose_expr(__builtin_constant_p(n), 7, 9) };
  return A * 100 + B * 10 + C;
}
int main(void) { unsigned buf[4]; struct push p = { buf, buf, buf + 4 }; printf("%d\n", f(&p, 2)); return 0; }
