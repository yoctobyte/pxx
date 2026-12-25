#include <cstdio>
struct V { int k; virtual ~V() {} };
struct A : V { int a = 3; static bool classof(const V *v) { return v->k == 1; } };
struct B : V { int b = 4; static bool classof(const V *v) { return v->k == 2; } };
template <class To, class From> struct CI { static To *doCastIfPossible(From *f) { return To::classof(f) ? static_cast<To *>(f) : nullptr; } };
template <class To, class From> decltype(auto) dyn(From *f) { return CI<To, From>::doCastIfPossible(f); }
struct R {
  int sum = 0;
  template <typename M> bool proc(V *const *vs, int n, bool (R::*P)(M *));
  bool pa(A *x) { sum += x->a; return true; }
  bool pb(B *x) { sum += 10 * x->b; return true; }
  bool run(V *const *vs, int n) { bool c = proc<A>(vs, n, &R::pa); c |= proc<B>(vs, n, &R::pb); return c; }
};
template <typename M> bool R::proc(V *const *vs, int n, bool (R::*P)(M *)) {
  bool ch = false;
  for (int i = 0; i < n; ++i)
    if (M *m = dyn<M>(vs[i])) ch |= (this->*P)(m);
  return ch;
}
int main() {
  A a; a.k = 1; B b; b.k = 2; A a2; a2.k = 1;
  V *vs[3] = {&a, &b, &a2};
  R r; bool c = r.run(vs, 3);
  std::printf("%d %d\n", c, r.sum);
}
