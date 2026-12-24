// WithColor (errs (), Warn ? 2 : 3) << 5; is an expression: a declarator's
// parentheses hold no comma of their own. It was read as declaring a
// function errs (llvm MarkupFilter.cpp: expected `)`).
#include <cstdio>
struct OS { int n = 0; };
OS &errs() { static OS o; return o; }
struct WithColor {
  OS &o; int c;
  WithColor(OS &o, int c) : o(o), c(c) {}
  WithColor &operator<<(int v) { o.n += v * c; return *this; }
};
int main() {
  bool Warn = true;
  WithColor(errs(), Warn ? 2 : 3) << 5 << 1;
  std::printf("%d\n", errs().n);
}
