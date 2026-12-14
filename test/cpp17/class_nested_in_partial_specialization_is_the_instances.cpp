// a class nested in a partial specialization's pattern is, in an
// instance, the instance's own (llvm's TrailingObjectsImpl<Align, BaseTy,
// TopTrailingObj, PrevTy, NextTy, MoreTys...>::RequiresRealignment::value
// named the pattern's member, undeclared in the C)
extern "C" int printf (const char *, ...);
template <typename P, typename N> struct Impl { static int f () { return 0; } };
template <typename P> struct Impl<P, int> {
  struct RR { static const bool value = sizeof (P) > 2; };
  static constexpr bool rr () { return RR::value; }
  static int f () { return RR::value ? 10 : 20; }
  static int g () { return rr () ? 1 : 2; }
};
template <int Al, typename B, typename P, typename... M> class Chain {
public:
  static constexpr unsigned long add (unsigned long s) { return s; }
};
template <int Al, typename B, typename P, typename N, typename... M>
class Chain<Al, B, P, N, M...> : public Chain<Al, B, N, M...> {
  typedef Chain<Al, B, N, M...> Parent;
  struct RR { static const bool value = alignof (P) < alignof (N); };
public:
  static constexpr bool rr () { return RR::value; }
  static constexpr unsigned long add (unsigned long s, unsigned long c, typename B::template X<M>::type... more) {
    return Parent::add ((rr () ? (s + alignof (N) - 1) / alignof (N) * alignof (N) : s) + sizeof (N) * c, more...);
  }
};
struct Bt { template <typename T> struct X { using type = unsigned long; }; };
int main () {
  printf ("%d %d %d %d\n", Impl<char, int>::f (), Impl<double, int>::f (), Impl<char, int>::g (), Impl<double, int>::g ());
  printf ("%d %d\n", (int) Chain<1, Bt, char, double>::add (1, 1), (int) Chain<1, Bt, char, int, double>::add (1, 1, 1));
  return 0;
}
