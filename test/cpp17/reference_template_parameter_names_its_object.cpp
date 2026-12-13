// A non-type template parameter of reference type (`template <const Sem &S>`,
// given the variable semA) names that object. pxx took the bare class
// variable for no entity, made the argument the value 0, and every
// instance read members of `(0)`: llvm APFloat.cpp:3636's
// convertIEEEFloatToAPInt<semIEEEdouble> (`S.minExponent`). A pointer
// parameter given &var still takes the address.
#include <stdio.h>
struct Sem { int minExponent; unsigned precision; };
static constexpr Sem semA = {-126, 24};
static constexpr Sem semB = {-1022, 53};
static int counter = 7;
struct X {
  const Sem *s;
  template <const Sem &S> int f () const {
    const int bias = (s == &semA) ? -S.minExponent : -(S.minExponent - 1);
    constexpr unsigned t = S.precision - 1;
    return bias * 1000 + (int) t;
  }
};
template <const Sem &S> const Sem *addr () { return &S; }
template <int *P> int bump () { return ++*P; }
template <int &R> int bump2 () { return R += 10; }
int main () {
  X a{&semA}, b{&semB};
  printf ("%d %d %d %d\n", a.f<semA> (), b.f<semB> (), addr<semA> () == &semA, addr<semB> () == &semB);
  int x = bump<&counter> ();
  int y = bump2<counter> ();
  printf ("%d %d %d\n", x, y, counter);
}
