#include <stdio.h>
#include <stdlib.h>
struct G { int k; G(int x) : k(x) {} ~G() { printf("~G%d\n", k); } };
static int ok(int x) noexcept { G g(x); if (x > 5) return x * 2; return x; }
static void ok2(int x) noexcept { try { if (x) throw x; } catch (int i) { printf("inside %d\n", i); } }
static int loop(int n) noexcept { int s = 0; for (int i = 0; i < n; i++) { if (i == 3) break; s += i; } return s; }
static void thrower() { throw 42; }
static void bad(int x) noexcept { G g(x); thrower(); }
int main(int argc, char **argv) {
  printf("%d %d %d\n", ok(3), ok(7), loop(10));
  ok2(9);
  try { thrower(); } catch (int i) { printf("caught %d\n", i); }
  fflush(0);
  if (argc > 1) { try { bad(1); } catch (...) { printf("must not reach\n"); } }
  return 0;
}
