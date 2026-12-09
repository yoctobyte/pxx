#include <stdio.h>
#include <memory>
struct T { int v; T(int x) : v(x) {} ~T() { printf("~T%d\n", v); } };
int main() { auto p = std::make_unique<T>(3); std::unique_ptr<T> q = std::move(p); printf("%d %d\n", q->v, p ? 1 : 0); return 0; }
