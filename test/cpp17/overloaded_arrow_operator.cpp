// x->m on a class object calls x.operator->() and applies -> to the
// result, again while that is still a class (unique_ptr, std::list's
// __allocated_obj guard).
#include <stdio.h>

struct N { int v = 5; int f() { return v + 1; } };

struct Plain { N *p; N *operator->() const { return p; } };

template <class A> struct Base { A *p; Base(A *x) : p(x) {} A *get() const { return p; } };
template <class A> struct Guard : Base<A> {
  using value_type = A;
  Guard(A *x) : Base<A>(x) {}
  value_type *operator->() const { return this->get(); }
};

// a chain: Outer's operator-> returns a Plain by value
struct Outer { N *p; Plain operator->() const { return Plain{p}; } };

template <class A> struct User {
  int run(A *x) { Guard<A> g(x); g->v = 9; return g->f(); }
};

int main() {
  N n;
  Plain pl{&n};
  Outer o{&n};
  int a = pl->f();
  int b = o->v;
  User<N> u;
  int c = u.run(&n);
  printf("%d %d %d %d\n", a, b, c, n.v);
  return 0;
}
