#include <cstdio>
#include <type_traits>
// a member whose default constructor is inaccessible, initialized by a
// default member initializer, keeps the implicit default constructor
// (llvm DWARFDebugArangeSetTest's WarningHandler, Error Err = Error::success ())
class E {
protected:
  E() : v(1) {}
public:
  E(E &&o) : v(o.v + 10) { o.v = 0; }
  static E ok() { return E(); }
  int v;
};
struct H {
  ~H() { std::printf("~H %d\n", Err.v); }
  E Err = E::ok();
};
struct G { E Err; };
static_assert(!std::is_default_constructible<G>::value, "");
static_assert(std::is_default_constructible<H>::value, "");
int use(H h) { return h.Err.v; }
int main() {
  H a;
  std::printf("%d\n", a.Err.v);
  std::printf("%d\n", use(H()));
}
