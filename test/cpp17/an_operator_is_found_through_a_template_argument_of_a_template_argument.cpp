#include <cstdio>
#include <utility>
namespace d { struct B { template <typename T> const B &operator<<(const T &) const { std::printf("member\n"); return *this; } }; }
namespace m { enum P { a, b }; }
namespace v { struct V { int x; }; }
template <typename T, unsigned N> struct S { T t; };
namespace m { const d::B &operator<<(const d::B &o, const S<std::pair<P, v::V>, 3> &) { std::printf("set %d\n", 1); return o; }
              const d::B &operator<<(const d::B &o, const S<P, 2> &) { std::printf("one %d\n", 2); return o; } }
namespace d { struct Q {}; void operator<<(Q, int); struct C { void run(); }; }
void d::C::run() { B b; S<std::pair<m::P, v::V>, 3> s{}; S<m::P, 2> t{}; b << s << t << 5; }
int main() { d::C c; c.run(); }
