// Function pointers in big initializer tables: a null entry and a function
// of the very type need no cast in the C (gcc insn-output.cc's
// operand_data[24276] wrote one cast per entry, and pxx's C stage made a
// procedure type per cast: "too many procedures"). Converting casts stay.
#include <stdio.h>
typedef bool (*pred_fn) (int, int);
static bool lt (int a, int b) { return a < b; }
static bool eq (int a, int b) { return a == b; }
static long widen (long a) { return a * 2; }
struct operand_data { pred_fn predicate; const char *constraint; };
static const operand_data table[] = { { 0, "" }, { lt, "r" }, { nullptr, "m" }, { eq, "" }, { &lt, "x" } };
int main () { pred_fn p = eq; pred_fn q = p; int (*w) (int) = (int (*) (int)) widen; int n = 0;
  for (const operand_data &d : table) if (d.predicate && d.predicate (1, 2)) n++;
  printf ("%d %d %d %d %d\n", n, table[0].predicate == nullptr, q (3, 3), table[4].predicate == lt, w != nullptr); return 0; }
