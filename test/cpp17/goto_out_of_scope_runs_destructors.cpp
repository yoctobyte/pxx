// equal to g++: a goto out of a block destroys the block's objects
// (gcc cp/tree.cc cp_walk_subtrees: `{ cp_unevaluated u; WALK_SUBTREE (...);
// ... }` where WALK_SUBTREE does `if (result) goto out;`, and the pxx-built
// cc1plus kept cp_unevaluated_operand raised: "lambda-expression in
// unevaluated context" on any lambda after <utility>).
#include <stdio.h>
static int depth, log_n;
static char log_s[64];
struct guard { char c; guard (char c) : c (c) { depth++; } ~guard () { depth--; log_s[log_n++] = c; } };
static int walk (int kind, int found) {
  int result = 0;
  switch (kind) {
    case 1: {
      guard u ('a');
      if (found) { result = 1; goto out; }
      break;
    }
    case 2: {
      guard u ('b');
      { guard v ('c'); if (found) goto out; }
      result = 2;
      break;
    }
  }
  result += 10;
 out:
  return result;
}
static int loop (int n) {
  int i = 0;
 again:
  {
    guard g ('L');
    if (++i < n) goto again;
  }
  return i;
}
int main () {
  int r1 = walk (1, 1), r2 = walk (1, 0), r3 = walk (2, 1), r4 = walk (2, 0), r5 = loop (3);
  log_s[log_n] = 0;
  printf ("%d %d %d %d %d depth=%d %s\n", r1, r2, r3, r4, r5, depth, log_s);
  return 0;
}
