// googletest 1.15 and leveldb:
//  - `::ns::KindOf<T>::value` with a leading `::` is a dependent VALUE:
//    gmock's GMOCK_KIND_OF_ is static_cast<TypeKind>(::testing::internal::
//    KindOf<type>::value), and pxx took the qualified name as a type and
//    wanted a functional cast's `(`;
//  - `K (BC ()).Sep (&r);` is a functional cast and a member call, not a
//    declaration of a function BC (leveldb's dbformat_test:
//    InternalKeyComparator (BytewiseComparator ()).FindShortestSeparator).
#include <type_traits>
#include <stdio.h>
namespace t { namespace i {
enum TypeKind { kBool, kInteger, kFloat, kOther };
template <class T> struct KindOf { enum { value = kOther }; };
template <> struct KindOf<int> { enum { value = kInteger }; };
template <> struct KindOf<double> { enum { value = kFloat }; };
template <TypeKind kF, class F, TypeKind kT, class T>
using Impl = std::integral_constant<bool, kF == kT>;
template <class F, class T>
using Conv = Impl<static_cast< ::t::i::TypeKind> (::t::i::KindOf<F>::value), F,
                  static_cast< ::t::i::TypeKind> (::t::i::KindOf<T>::value), T>;
template <class F> struct Holder { static const int q = static_cast<int> (::t::i::KindOf<F>::value); };
} }
struct B { int v = 4; };
static const B *BC () { static B b; return &b; }
struct K {
  const B *b;
  explicit K (const B *p) : b (p) {}
  void Sep (int *r) const { *r = b->v + 1; }
  const K *self () const { return this; }
};
int main () {
  int r = 0, s = 0;
  K (BC ()).Sep (&r);
  K (BC ()).self ()->Sep (&s);
  printf ("%d %d %d %d %d\n", (int) t::i::Conv<int, int>::value, (int) t::i::Conv<int, double>::value,
          t::i::Holder<double>::q, r, s);
}
