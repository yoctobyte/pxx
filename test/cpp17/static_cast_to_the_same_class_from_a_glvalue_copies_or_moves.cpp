// static_cast<T> (e) with e a glvalue of class T is a direct-
// initialization: a copy from an lvalue, a move from an xvalue. From a
// prvalue it is the object itself (no extra move). The shape of llvm
// any_cast's `static_cast<T> (std::move (*any_cast<U> (&Value)))`.
#include <cstdio>
#include <memory>
#include <utility>
struct T {
  T() = default;
  T(const T &o) : c(o.c + 1), m(o.m) {}
  T(T &&o) : c(o.c), m(o.m + 1) {}
  int c = 0, m = 0;
};
template <class U> U castm(T &x) { return static_cast<U>(std::move(x)); }
template <class U> U castc(T &x) { return static_cast<U>(x); }
struct M { std::unique_ptr<int> p; };
int main() {
  T a;
  T b = castm<T>(a);
  T c = castc<T>(a);
  T e = static_cast<T>(a);
  T f = (T)a;
  T g = static_cast<T>(T());
  M m{std::make_unique<int>(7)};
  M n = static_cast<M>(std::move(m));
  std::printf("%d%d %d%d %d%d %d%d %d%d %d %d\n", b.c, b.m, c.c, c.m, e.c, e.m, f.c, f.m, g.c, g.m, *n.p, (int)(m.p == nullptr));
}
