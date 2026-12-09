#include <stdio.h>
struct B { int v; B(int x) : v(x) {} virtual ~B() { printf("~B %d\n", v); } virtual const char *who() const { return "B"; } };
struct D : B { D(int x) : B(x) {} ~D() { printf("~D\n"); } const char *who() const { return "D"; } };
struct G { int k; G(int x) : k(x) { printf("G%d\n", k); } ~G() { printf("~G%d\n", k); } };
static int depth(int n) { G g(n); if (n == 0) throw D(42); return depth(n - 1) + 1; }
static int early(int x) { G g(100 + x); try { G h(200 + x); if (x) return 1; } catch (...) { return 2; } return 0; }
static void rethrower() { try { throw 9; } catch (int i) { printf("inner %d\n", i); throw; } }
static int s = 0;
static void thr(int x) { if (x > 2) throw x; }
static void locals() {
  int n = 0; long acc = 1; double d = 0.5;
  try { for (int i = 0; i < 10; i++) { n++; acc *= 3; d += 1.0; thr(i); } } catch (int k) { printf("k %d n %d acc %ld d %.1f\n", k, n, acc, d); }
}
int main() {
  try { depth(3); } catch (const B &b) { printf("caught %s %d\n", b.who(), b.v); }
  printf("early %d\n", early(1)); printf("early %d\n", early(0));
  try { rethrower(); } catch (int i) { printf("outer %d\n", i); }
  try { throw "str"; } catch (const char *p) { printf("ptr %s\n", p); }
  for (int i = 0; i < 4; i++) {
    try { try { if (i & 1) throw i; s += 10; } catch (long) { printf("no\n"); } }
    catch (int k) { if (k == 3) continue; printf("k %d\n", k); }
    s++;
  }
  printf("s %d\n", s);
  try { try { throw G(5); } catch (G &g) { printf("in %d\n", g.k); throw; } } catch (G g) { printf("out %d\n", g.k); }
  locals();
  return 0;
}
