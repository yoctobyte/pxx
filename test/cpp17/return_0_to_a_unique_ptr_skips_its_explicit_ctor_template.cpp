#include <memory>
#include <cstdio>
struct A { virtual ~A() {} };
std::unique_ptr<A> f(int k) { if (k) return std::make_unique<A>(); return 0; }
struct P { explicit P(int *) { std::puts("ptr"); } P(decltype(nullptr)) { std::puts("null"); } };
P g() { return 0; }
int main() { auto a = f(0); auto b = f(1); P p = g(); std::printf("%d %d\n", a == nullptr, b != nullptr); return 0; }
