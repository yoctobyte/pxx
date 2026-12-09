#include <stdio.h>
struct E { int v; E(int x) : v(x) { printf("E%d\n", v); } E(const E &o) : v(o.v) { printf("copyE\n"); } ~E() { printf("~E%d\n", v); } };
struct G { ~G() { printf("~G\n"); } };
static void f(int k) { G g; if (k) throw E(k); printf("no throw\n"); }
int main() {
  try { f(0); f(7); } catch (const E &e) { printf("caught %d\n", e.v); }
  try { throw 5; } catch (int i) { printf("int %d\n", i); } catch (...) { printf("other\n"); }
  E local(3);
  try { throw local; } catch (E e) { printf("by value %d\n", e.v); }
  for (int i = 0; i < 3; i++) { try { if (i == 1) break; } catch (...) {} }
  return 0;
}
