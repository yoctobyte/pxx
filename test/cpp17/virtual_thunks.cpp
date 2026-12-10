// Calls and deletes through a virtual base pointer go through virtual
// thunks (_ZTv<offset>_<vcall>_...): `this` is adjusted by a vcall offset
// read from the vtable. libstdc++'s basic_ostringstream destructor is one;
// the emitter had no rule for them (an undeclared _ZTv0_n24_... symbol).
// Also: a derived* -> virtual base* conversion of an expression with a
// side effect evaluated it twice (`V *p = new A` built two A's), and now
// reads the virtual base's offset from the vtable.
// Classes deriving directly from the virtual base only: construction of a
// virtual base from a base-object constructor (VTTs) is not done yet.
#include <stdio.h>
struct V {
  int v;
  V() : v(10) {}
  virtual ~V() { printf("~V %d\n", v); }
  virtual int f() { return 1; }
  virtual int g(int k) { return k; }
};
struct A : virtual V {
  int a;
  A() : a(20) {}
  ~A() { printf("~A %d\n", a); }
  int f() override { return a + v; }
};
struct B : virtual V {
  long pad[3];
  int b;
  B() : b(300) { pad[0] = pad[1] = pad[2] = 0; }
  int g(int k) override { return b + k + v; }
};
static int made = 0;
static A *make() { made++; return new A; }
int main() {
  V *p = new A;
  printf("%d %d\n", p->f(), p->g(5));
  delete p;
  V *q = make();
  printf("%d %d made %d\n", q->f(), q->g(1), made);
  delete q;
  B bb;
  V *r = &bb;
  V &rr = bb;
  printf("%d %d %d\n", r->g(7), rr.g(8), r->f());
  return 0;
}
