// A closure's captures are laid out as g++ does: explicit captures in the
// capture list's order (`this` included where it is written), then the
// implicit ones in the order the body first uses them; a default capture
// leaves out a `this` the body never uses. pxx put `this` after the explicit
// captures, or first for a default capture, and always captured it under
// one: [a, this, b] was 16 bytes (g++ 24), [=, &b] 24 (g++ 16). A closure
// passed between pxx- and g++-built objects disagreed on its layout.
#include <cstdio>
#include <cstring>
static int A = 0x11, B = 0x22;
template <class L> void dump(const char* t, const L& l) {
  printf("%-10s %2zu:", t, sizeof(L));
  for (unsigned i = 0; i + 4 <= sizeof(L); i += 4) {
    int w; memcpy(&w, (const char*)&l + i, 4);
    printf(" %s", w == A ? "a" : w == B ? "b" : w == 0x55 ? "n" : "p");
  }
  printf("\n");
}
struct W { int n = 0x55;
  int m() const { return n; }
  void go () { int a = A, b = B;
    dump("this,a,b", [this, a, b] { return n + a + b; });
    dump("a,this,b", [a, this, b] { return n + a + b; });
    dump("=,a-first", [=] { return a + n + b; });
    dump("=,no-this", [=] { return a + b; });
    dump("=,call", [=] { return a + m(); });
    dump("b,a", [b, a] { return b + a; });
    dump("&", [&] { return a + b + n; });
    dump("=,&b", [=, &b] { return a + b; });
    dump("&,=n", [&, a] { return a + n; });
    dump("gen=", [=] (auto x) { return a + n + b + x; });
    auto outer = [=] { auto inner = [=] { return b + n; }; return inner(); };
    dump("nested", outer);
    printf("%d %d %d\n", [=] { return a + n + b; }(), [=] (auto x) { return a + n + x; }(1), outer());
  } };
int main() { W w; w.go(); }
