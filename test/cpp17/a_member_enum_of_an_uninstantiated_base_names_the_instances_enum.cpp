// Upd::Strategy::Lazy, Strategy a member enum of the base GenUpd<Upd, Tree>
// not instantiated yet: the qualifier is the instance's enum, as a member
// typedef found that way already was. It was the primary template's enum,
// and no constructor of Upd took it (llvm DomTreeUpdater (DT,
// DomTreeUpdater::UpdateStrategy::Eager) in 8 Transforms/Utils units).
#include <cstdio>
template <typename D, typename T> struct GenUpd {
  enum class Strategy : unsigned char { Eager = 0, Lazy = 1 };
  explicit GenUpd(Strategy s) : s(s) {}
  GenUpd(T &t, Strategy s) : s(s), t(&t) {}
  Strategy s; T *t = nullptr;
};
struct Tree { int n = 5; };
struct Upd : GenUpd<Upd, Tree> {
  using Base = GenUpd<Upd, Tree>;
  using Base::Base;
};
int main() {
  Tree t;
  Upd u(t, Upd::Strategy::Lazy);
  Upd v(Upd::Strategy::Eager);
  std::printf("%d %d %d\n", (int)u.s, u.t->n, (int)v.s);
}
