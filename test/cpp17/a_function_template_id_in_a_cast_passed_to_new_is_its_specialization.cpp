// new PassInfo (PassInfo::NormalCtor_t (callDefaultCtor<W>)): the function
// template-id in a functional cast, an argument of a new-expression, is its
// specialization. The emitted C named the bare template (llvm's
// INITIALIZE_PASS: "undeclared identifier 'callDefaultCtor'").
#include <cstdio>
#include <type_traits>
struct Pass { virtual ~Pass() = default; virtual int id() const = 0; };
struct PassInfo { typedef Pass *(*NormalCtor_t)(); NormalCtor_t C; PassInfo(NormalCtor_t c) : C(c) {} };
template <class P> Pass *callDefaultCtor() {
  if constexpr (std::is_default_constructible_v<P>) return new P();
  else return nullptr;
}
namespace {
class W : public Pass { public: int id() const override { return 42; } };
class V : public Pass { public: V(int) {} int id() const override { return 1; } };
}
static void initW() {
  PassInfo *PI = new PassInfo(PassInfo::NormalCtor_t(callDefaultCtor<W>));
  PassInfo *PV = new PassInfo(PassInfo::NormalCtor_t(callDefaultCtor<V>));
  Pass *p = PI->C(); std::printf("%d %d\n", p->id(), PV->C() == nullptr); delete p; delete PI; delete PV;
}
int main() { initW(); }
