// [namespace.udecl]/3: constructors that `using Base::Base;` inherits take
// part in is_constructible, so optional::emplace, constrained on it, is
// viable (llvm's optional<DomTreeUpdater>::emplace (DT, Lazy) over
// GenericDomTreeUpdater, ExpandMemCmp.cpp and three more).
#include <cstdio>
#include <optional>
#include <type_traits>
struct DT { int n = 7; };
struct PDT { int m = 9; };
template <class Derived, class DomT, class PostT> class GU {
public:
  enum class UpdateStrategy : unsigned char { Eager = 0, Lazy = 1 };
  explicit GU(UpdateStrategy s) : S(s) {}
  GU(DomT &d, UpdateStrategy s) : D(&d), S(s) {}
  GU(DomT *d, UpdateStrategy s) : D(d), S(s) {}
  GU(PostT *p, UpdateStrategy s) : P(p), S(s) {}
  ~GU() {}
  DomT *D = nullptr; PostT *P = nullptr; UpdateStrategy S;
};
class U : public GU<U, DT, PDT> {
public:
  using Base = GU<U, DT, PDT>;
  using Base::Base;
  ~U() { }
};
int main() {
  DT d;
  std::printf("%d\n", (int)std::is_constructible<U, DT *, U::UpdateStrategy>::value);
  std::optional<U> o;
  o.emplace(&d, U::UpdateStrategy::Lazy);
  std::printf("%d %d\n", o->D->n, (int)o->S);
}
