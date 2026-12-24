// A generic lambda's operator() is a template of its own; in an instance
// of the enclosing function template it was instantiated from the
// pattern's body, where Ty was still a parameter ("a dependent name
// outside a template instantiation"). llvm TableGen's
// PredicateListMatcher<P>::contains<Ty> () { return any_of (Predicates,
// [&] (auto &P) { return isa<Ty> (P.get ()); }); }
#include <algorithm>
#include <cstdio>
#include <memory>
#include <vector>
template <class To, class From> bool isa(const From &v) { return To::classof(v); }
struct P { int k; };
struct A { static bool classof(const P *p) { return p->k == 1; } static int v() { return 7; } };
struct B { static bool classof(const P *p) { return p->k == 2; } static int v() { return 9; } };
template <class PT> struct L {
  std::vector<std::unique_ptr<PT>> Preds;
  template <typename Ty> bool contains() const {
    return std::any_of(Preds.begin(), Preds.end(), [&](auto &X) { return isa<Ty>(X.get()); });
  }
};
template <class To, class F> int get(const F &) { return To::v(); }
template <typename Ty> int f() { return [&](auto x) { return get<Ty>(x); }(1); }
template <typename Ty> int g() { return [&](auto x) { return Ty::v() + x; }(1); }
int main() {
  L<P> l; l.Preds.push_back(std::make_unique<P>(P{1}));
  std::printf("%d %d %d %d %d\n", l.contains<A>(), l.contains<B>(), f<A>(), g<A>(), g<B>());
}
