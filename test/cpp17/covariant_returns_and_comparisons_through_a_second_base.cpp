#include <initializer_list>
#include <cstdio>
#include <memory>
struct B { int b = 1; virtual ~B() { std::printf("~B "); } virtual int v(int x = 1) const { return x; } virtual B *clone() const { return new B(*this); } virtual const B &self(int) const { return *this; } virtual B *none() { return nullptr; } };
struct D1 : B { int a[3] = { 1, 2, 3 }; ~D1() override { std::printf("~D1 "); } int v(int x = 2) const override { return a[1] * 100 + x; } D1 *clone() const override { return new D1(*this); } };
struct P2 { long pad = 5; virtual int w() { return 7; } virtual ~P2() {} };
struct M : P2, D1 { int w() override { return 8; } int v(int x) const override { return D1::v(x) + 1; } M *clone() const override { return new M(*this); } const M &self(int k) const override { return *this; } M *none() override { return nullptr; } };
struct M2 : M { int q = 9; M2 *clone() const override { return new M2(*this); } int v(int x) const override { return q * 1000 + x; } };
struct VB { long z = 3; virtual VB *me() { return this; } virtual int id() { return 1; } virtual ~VB() {} };
struct VD : virtual VB { long y = 4; VD *me() override { return this; } int id() override { return 2; } };
struct VE : P2, VD { VE *me() override { return this; } int id() override { return 3; } };
struct X1 { long x = 1; virtual ~X1() {} }; struct X2 { long x = 2; virtual ~X2() {} };
struct X12 : X1, X2 { };
struct F1 { virtual X2 *get() { static X2 x; return &x; } virtual int after() { return 11; } virtual ~F1() {} };
struct F2 : F1 { X12 o; X12 *get() override { return &o; } int after() override { return 12; } virtual int more() { return 13; } };
struct F3 : F2 { X12 *get() override { return &o; } int more() override { return 14; } };
int main() {
  M m; B *b = &m; D1 *d = &m; P2 *p = &m; M *mm = &m; const M *cm = &m;
  std::printf("%d%d%d%d%d%d %d%d\n", mm == b, b == mm, d == mm, p == mm, cm != b, d == b, mm != p, mm <= b);
  M *nm = nullptr; B *nb = nullptr; std::printf("%d %d %d\n", nm == nb, nm == b, nb != mm);
  for (B *q : { static_cast<B *>(new M), static_cast<B *>(new M2), static_cast<B *>(new D1), new B }) { std::unique_ptr<B> g(q), c(q->clone()); std::printf("%d %d %d %d ", c->v(5), c->b, c->self(1).v(6), c->none() == nullptr); }
  std::puts("");
  D1 *dc = static_cast<D1 *>(&m)->clone(); std::printf("%d %d ", dc->v(7), dc->a[2]); delete dc; std::puts("");
  M2 m2; M *mc = static_cast<M &>(m2).clone(); std::printf("%d %ld ", mc->v(1), mc->pad); delete mc; std::puts("");
  VE e; VB *vb = &e; VD *vd = &e; std::printf("%d %d %d %ld %ld %d\n", vb->me() == vb, vd->me() == vd, e.me() == &e, vb->me()->z, vd->me()->y, vb->me()->id());
  F2 f; F3 g; F1 *f1 = &f, *g1 = &g; F2 *g2 = &g; std::printf("%ld %d %ld %d %ld %ld %d\n", f1->get()->x, f1->after(), g1->get()->x, g1->after(), g2->get()->X1::x, f.get()->X2::x, g2->more());
}
