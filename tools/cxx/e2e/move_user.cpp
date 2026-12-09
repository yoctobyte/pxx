#include <stdio.h>
#include <utility>
struct B { int *p; B(int v) : p(new int(v)) {} B(B &&o) noexcept : p(o.p) { o.p = nullptr; printf("move\n"); }
  ~B() { delete p; } };
int main() { B a(1); B c(std::move(a)); printf("%d %d\n", a.p == nullptr, *c.p); return 0; }
