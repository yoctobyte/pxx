// a member function body of a nested class is a complete-class context of
// the enclosing class too ([class.mem]): it may call a member template the
// enclosing class declares after the nested class (llvm APFloat's
// `union Storage`, whose constructor template calls
// `usesLayout<IEEEFloat> (Semantics)`, declared later in APFloat). The `<`
// was read as a comparison ("node kind 76").
#include <cstdio>
#include <utility>
struct IEEE { int v; IEEE(int a) : v(a) {} };
struct APF {
  union Storage {
    IEEE I;
    template <typename... A> Storage(int sem, A &&... a) : I(0) {
      if (usesLayout<IEEE>(sem)) { I.v = sem + 100 + (int)sizeof...(a); return; }
      I.v = later_value(sem);
    }
  } U;
  struct Inner {
    struct Deep { int get() const { return APF::k * twice<int>(3); } };
    int f() const { Deep d; return d.get() + Size; }
  };
  template <typename T> static bool usesLayout(int s) { return s > 1; }
  template <typename T> static T twice(T t) { return t * 2; }
  static int later_value(int s) { return s - 50; }
  static constexpr int k = 10;
  enum { Size = 4 };
  APF(int s) : U(s, 'x') {}
};
int main() {
  APF a(5), b(1); APF::Inner in;
  std::printf("%d %d %d\n", a.U.I.v, b.U.I.v, in.f());
  return 0;
}
