#include <stdio.h>
#include <utility>
#include <vector>
#include <string>
// googletest 1.15 RegisterTest: `new FactoryImpl{std::move(factory)}` with an
// explicit FactoryImpl(Factory) and a base whose copy is deleted. pxx passed
// the braced list on as one argument; the implicit move constructor took it
// and called the deleted base copy (undefined at link). new T{a, b} of a
// class with constructors (none taking initializer_list) is direct-list-
// initialization: the elements are the arguments.
struct Base {
  virtual ~Base() = default;
  virtual int Create() = 0;
 protected:
  Base() {}
 private:
  Base(const Base &) = delete;
  Base &operator=(const Base &) = delete;
};
template <class F> Base *Reg(F factory) {
  class Impl : public Base {
   public:
    explicit Impl(F f) : f_(std::move(f)) {}
    int Create() override { return f_(); }
   private:
    F f_;
  };
  return new Impl{std::move(factory)};
}
struct P { int a, b; P(int x, int y) : a(x), b(y) {} };
struct Q { int v; explicit Q(int x) : v(x * 2) {} Q(const Q &o) : v(o.v + 100) {} };
int main () {
  int k = 41;
  Base *b = Reg ([k] () { return k + 1; });
  P *p = new P {3, 4};
  Q *q = new Q {5};
  Q q0 (1); Q *q2 = new Q {q0};
  auto *v = new std::vector<int> {7, 8, 9};
  auto *w = new std::vector<int> {3};
  auto *s = new std::string {"hi"};
  printf ("%d %d %d %d %d %zu %d %zu %s\n", b->Create (), p->a, p->b, q->v, q2->v, v->size (), (*v)[2], w->size (), s->c_str ());
  delete b;
}
