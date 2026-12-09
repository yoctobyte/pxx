// Partial specializations chosen from arguments as written, value arguments
// nested in other arguments, member typedefs through a concrete
// specialization, a decltype naming a base member (libstdc++'s hashtable
// and type_traits shapes).
#include <stdio.h>

template <typename Tp, Tp v> struct ic { static constexpr Tp value = v; };
template <bool B> using bc = ic<bool, B>;
template <bool U> struct traits { using uk = bc<U>; };
template <typename K, typename V> struct pr { K first; V second; };
struct sel {};

// selected by a defaulted bool that folds T::uk::value (_Map_base)
template <typename K, typename V, typename X, typename T, bool U = T::uk::value> struct mb { };
template <typename K, typename V, typename T> struct mb<K, pr<const K, V>, sel, T, false> {
  using mapped_type = char;
};
template <typename K, typename V, typename T> struct mb<K, pr<const K, V>, sel, T, true> {
  using mapped_type = V;
};
template <typename K, typename Val, typename X, typename T> struct ht : public mb<K, Val, X, T> { };
template <typename K, typename V> struct um {
  typedef ht<K, pr<const K, V>, sel, traits<true>> H;
  typedef typename H::mapped_type mapped_type;
};

// written at top level: pr<const int, long> against pr<const K, V>
typedef pr<const int, long> P;
typedef mb<int, P, sel, traits<true>> MBT;
typedef mb<int, P, sel, traits<false>> MBF;
template <class H> struct MT { typedef typename H::mapped_type type; };

// a bool argument inside another template's arguments keeps its value
template <bool U> struct tr2 { static constexpr bool uk = U; };
template <typename K, typename T, bool U = T::uk> struct mb2 { int z = 4; };
template <typename K, typename T> struct mb2<K, T, true> { int z = 9; };
template <typename K, typename T> struct ht2 : public mb2<K, T> { };

// a decltype in a member alias names a member of the class's base
struct other_impl {
  template <typename F> static long _S_test(int);
  template <typename...> static char _S_test(...);
};
struct D : other_impl { using t2 = decltype(_S_test<int>(0)); };

int main() {
  printf("%d %d\n", (int)sizeof(um<int, long>::mapped_type), (int)sizeof(um<int, short>::mapped_type));
  printf("%d %d\n", (int)sizeof(MT<MBT>::type), (int)sizeof(MT<MBF>::type));
  printf("%d\n", (int)traits<true>::uk::value + (int)traits<false>::uk::value);
  ht2<int, tr2<true>> h;
  ht2<int, tr2<false>> g;
  printf("%d %d\n", h.z, g.z);
  printf("%d\n", (int)sizeof(D::t2));
  return 0;
}
