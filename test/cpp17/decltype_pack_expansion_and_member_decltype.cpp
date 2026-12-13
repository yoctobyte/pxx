// decltype in a pack expansion takes each element, not the whole pack;
// decltype of a class template's member is the instance's type
// (LLVM's zippy: ZippyIteratorTuple<ItType, decltype (storage), ...>)
extern "C" int printf (const char *, ...);
template <typename T, typename U> struct same { static const int value = 0; };
template <typename T> struct same<T, T> { static const int value = 1; };
template <typename... I> struct zi { static const int n = sizeof... (I); };
template <int K> struct tag {};
template <int K> tag<K> f ();
template <int... N> struct A1 { using type = zi<decltype (f<N> ())...>; };
template <typename... A> struct tup {};
template <typename S> struct P;
template <typename... A> struct P<tup<A...>> { using type = zi<A...>; };
template <typename S> struct Q { using type = S; };
template <typename A> struct D1 { A st; using t = decltype (st); };
template <typename A> struct D2 { A st; using t = typename Q<decltype (st)>::type; };
template <typename... A> struct C1 { tup<A...> st; using t = typename P<decltype (st)>::type; };
int main () {
  using T = A1<1, 2>::type;
  printf ("%d %d %d\n", T::n, same<T, zi<tag<1>, tag<2>>>::value, same<T, zi<tag<2>, tag<2>>>::value);
  printf ("%d %d %d\n", same<D1<char>::t, char>::value, same<D2<long>::t, long>::value, same<C1<char, long>::t, zi<char, long>>::value);
  return 0;
}
