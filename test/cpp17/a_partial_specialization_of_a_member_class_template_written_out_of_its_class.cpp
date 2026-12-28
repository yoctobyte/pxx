#include <cstdio>
#include <utility>
struct FB {
  template <typename F, typename A, typename S> struct TS;
};
template <typename F, typename A, typename R, typename... Args>
struct FB::TS<F, A, R(Args...)> {
  template <typename F2> TS(F2 &&f, const A &a) : impl(std::forward<F2>(f), a) {}
  R run(Args... as) { return impl.fn(as...) + impl.k; }
private:
  struct Impl : A {
    template <typename F2> Impl(F2 &&f, const A &a) : A(a), fn(std::forward<F2>(f)) {}
    F fn;
  } impl;
};
struct Al { int k = 3; };
struct GC { template <typename F, typename S> struct TS; };
template <typename F> struct GC::TS<F, int> { F v; int get() { return (int)sizeof(F) * 100 + v; } };
template <typename F, typename R> struct GC::TS<F, R()> { F v; int get() { return (int)sizeof(F) * 10 + v; } };
struct FD { template <typename F, typename S> struct TS { F v; int get() { return v; } }; };
int main2() {
  GC::TS<short, int> a{3};
  GC::TS<long, int()> b{4};
  return a.get() * 1000 + b.get();
}
int main() {
  auto l = [](int x) { return x * 2; };
  FB::TS<decltype(l), Al, int(int)> t(l, Al());
  std::printf("%d %d\n", t.run(5), main2());
}
