// A call through a pointer to member function that returns a class by
// value (through the hidden result pointer): o.*pmf, p->*pmf, a virtual
// target, and the result used as a temporary. The shape of llvm's
// checkedOp, (ALHS.*Op)(ARHS, Overflow) returning an APInt.
#include <cstdio>
#include <cstdint>
#include <optional>
struct A {
  uint64_t *p; unsigned w;
  A(unsigned W, uint64_t v) : p(new uint64_t[1]{v}), w(W) {}
  A(const A &o) : p(new uint64_t[1]{o.p[0]}), w(o.w) {}
  virtual ~A() { delete[] p; }
  A add_ov(const A &r, bool &ov) const { A t(w, p[0] + r.p[0]); ov = t.p[0] < p[0]; return t; }
  virtual A twice() const { return A(w, p[0] * 2); }
  int64_t get() const { return (int64_t)p[0]; }
};
struct B : A {
  B(uint64_t v) : A(64, v) {}
  A twice() const override { return A(w, p[0] * 3); }
};
namespace {
template <typename T, typename F> std::optional<T> op(T L, T R, F Op) {
  A a(64, L), b(64, R);
  bool ov;
  A out = (a.*Op)(b, ov);
  if (ov) return std::nullopt;
  return out.get();
}
}
template <typename T> std::optional<T> add(T L, T R) { return op(L, R, &A::add_ov); }
int main() {
  auto x = add<int64_t>(10, 1);
  auto y = add<int64_t>(-1, 1);
  A (A::*tw)() const = &A::twice;
  B b(5);
  const A *pa = &b;
  A t = (pa->*tw)();
  std::printf("%d %ld %d %ld %ld\n", (int)x.has_value(), (long)x.value_or(0), (int)y.has_value(), (long)t.get(),
              (long)(A(64, 4).*tw)().get());
}
