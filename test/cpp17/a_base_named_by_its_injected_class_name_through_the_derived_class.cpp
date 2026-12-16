// `typename A::B` inside A<D> : B<D> names the base B<D> by its injected
// class name ([class.pre], [temp.local]), wherever the template B lives.
// As the last name of a qualified type pxx found the template's bare name
// instead, which was no type: BaseT was int, sizeof (BaseT) 4, and
// `using BaseT::g` brought nothing in. llvm's iterator_adaptor_base does
// `using BaseT = typename iterator_adaptor_base::iterator_facade_base;
// using BaseT::operator++;` (reported by frank, from LLVM unit tests).
#include <cstdio>
namespace ib {
template <class D> struct B { int f () { return 7; } int g (int) { return 8; } };
template <class D> struct A : B<D> {
  using BaseT = typename A::B;
  using BaseT::g;
  int g () { return 1; }
  int h () { return BaseT::f () + sizeof (BaseT) + g (0); }
};
struct X : A<X> {};
namespace ns { template <class D> struct C { char pad[40]; }; }
template <class D> struct E : ns::C<D> {
  using BaseT = typename E::C;
  typedef typename E::C BaseU;
  int h () { return sizeof (BaseT) * 100 + sizeof (BaseU); }
};
int run () {
  X x;
  E<int> e;
  std::printf ("%d %d %d\n", x.h (), x.g (5), e.h ());
  return 0;
}
}
int main () { return ib::run (); }
