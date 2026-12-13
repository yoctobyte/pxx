// a class template specialization named while its argument's template is
// only declared is the same class as the one named after the definition:
// cmake's cmAlgorithms.h `template <typename T> class BT; using
// cmBTStringRange = cmRange<std::vector<BT<std::string>>::const_iterator>;`
extern "C" int printf (const char *, ...);
template <typename T> struct Al { using const_pointer = const T *; };
template <typename P, typename C> struct NI {
  P p;
  explicit NI (const P &q) : p (q) {}
};
template <typename T, typename A = Al<T>> struct Vec {
  using me = Vec;
  using a = A;
  using const_iterator = NI<typename A::const_pointer, Vec>;
  T *d;
  const_iterator cbegin () const { return const_iterator (d); }
};
template <typename T> class X;
using E = Vec<X<int>>::me;
using EA = Vec<X<int>>::a;
using CI = Vec<X<int>>::const_iterator;
template <typename T> class X { public: T a; };
template <typename U, typename V> struct same { enum { v = 0 }; };
template <typename U> struct same<U, U> { enum { v = 1 }; };
int sum (CI i) { return i.p->a; }
int main () {
  X<int> x {5};
  Vec<X<int>> v;
  v.d = &x;
  CI i = v.cbegin ();
  printf ("%d %d %d %d %d\n", (int) same<E, Vec<X<int>>>::v, (int) same<EA, Al<X<int>>>::v,
          (int) same<E, Vec<X<int>>::me>::v, i.p->a, sum (v.cbegin ()));
  return 0;
}
