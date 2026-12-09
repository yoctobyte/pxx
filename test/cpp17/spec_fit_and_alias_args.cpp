// Partial specializations chosen for a qualifier at parse time, and alias
// templates as template arguments (libstdc++'s _Map_base / __umap_traits).
#include <stdio.h>
#include <type_traits>

// a `const K` specialization does not fit MB<int, ...>, and a bool literal
// picks between the true and false ones
template <class K, class W, bool B> struct MB { };
template <class K, class W> struct MB<K, W, true> { using mt = W; static const int id = 1; };
template <class K, class W> struct MB<K, W, false> { using mt = long; static const int id = 2; };
template <class K, class W, bool B> struct MB<const K, W, B> : MB<K, W, B> { static const int id = 3; };

// a typedef of a concrete specialization names its members
using MBT = MB<int, short, true>;

// an alias template's specialization is the type it names
template <bool A, bool C> struct TT { };
template <bool X> using UT = TT<X, true>;
template <class T> struct S { static const int id = 0; };
template <bool A> struct S<TT<A, true>> { static const int id = 4; };

int main() {
  MB<int, int, true>::mt a = 3;
  MB<int, int, false>::mt b = 4;
  MBT::mt c = 5;
  printf("%d %d %d %d\n", a, (int)b, (int)sizeof(b), (int)c);
  printf("%d %d\n", MB<int, int, true>::id, MB<int, int, false>::id);
  printf("%d %d %d\n", (int)std::is_same<UT<false>, TT<false, true>>::value, S<UT<false>>::id,
         (int)std::is_same<S<UT<false>>, S<TT<false, true>>>::value);
  return 0;
}
