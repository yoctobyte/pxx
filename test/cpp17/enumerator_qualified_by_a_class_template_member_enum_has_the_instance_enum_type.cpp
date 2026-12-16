#include <cstdio>
template <class D> struct opt { D v; void set(const D &x) { v = x; } };
template <class Ty> struct init_t { const Ty &I; template <class O> void apply(O &o) const { o.set(I); } };
template <class Ty> init_t<Ty> init(const Ty &v) { return init_t<Ty>{v}; }
template <int K> struct Base {
  template <typename... Ts> int run(Ts... a) { opt<OptionValue> o; (a.apply(o), ...); return (int)o.v + K; }
  enum class OptionValue { Val = 3, Other = 5 };
  enum Kind { KA = 7, KB = 9 };
  int run1(OptionValue v) { return (int)v + K; }
  int run3(Kind k) { return (int)k + K; }
  int inside() { return run1(OptionValue::Other) + run3(Kind::KB) + run3(KA); }
};
struct Test : Base<10> {
  int go() { return run(init(OptionValue::Other)) * 1000 + run1(OptionValue::Val); }
  int go3() { return run3(Kind::KA) + run3(KB); }
};
int main() {
  Test t; Base<20> b;
  std::printf("%d %d %d %d\n", t.go(), t.go3(), b.inside(), b.run1(Base<20>::OptionValue::Val));
}
