// A class local to a function template is the instance's own class in
// template-ids and member pointers: Parser<Arguments> and &Arguments::V
// named the pattern and the clone (cmake's cmArgumentParser Bind in
// cmCMakeHostSystemInformationCommand). W<char> A::* as written is the
// same type as decltype (&A::w).
#include <stdio.h>
#include <string>
#include <type_traits>
#include <vector>
template <typename R> int run (R) {
  struct A { std::string V; int k; };
  using M = std::string A::*;
  return std::is_same<decltype (&A::V), std::string A::*>::value * 1000 + std::is_same<decltype (&A::V), M>::value * 100
       + std::is_same<decltype (&A::k), int A::*>::value * 10 + std::is_same<decltype (A::k), int>::value;
}

template <class C> struct W { C c; };
struct Q { int q; };
template <typename R> int run2 (R) {
  struct A { Q v; W<char> w; int k; };
  return std::is_same<decltype (&A::v), Q A::*>::value * 100 + std::is_same<decltype (&A::w), W<char> A::*>::value * 10
       + std::is_same<W<char>, decltype (A::w)>::value;
}

template <typename T> struct mpc { typedef T type; };
template <typename T, typename U> struct mpc<U T::*> { typedef T type; };
template <typename T> using mpc_t = typename mpc<T>::type;
struct PR { int err = 0; };
template <typename Result> struct Parser {
  int n = 0;
  template <typename T, typename cT = mpc_t<T>, typename = std::enable_if_t<std::is_base_of<cT, Result>::value || std::is_same<cT, Result>::value>>
  Parser &Bind (const char *, T member) { Result r; (void) (r.*member); ++n; return *this; }
};
template <typename Range> int Query (Range args) {
  struct Arguments : public PR { std::string ValueName; bool SubKeys = false; };
  Parser<Arguments> p;
  p.Bind ("VALUE", &Arguments::ValueName).Bind ("SUBKEYS", &Arguments::SubKeys).Bind ("ERR", &Arguments::err);
  return p.n + (int) args.size ();
}

int main () { std::vector<int> v{ 1, 2 }; printf ("%d %d %d\n", run (3), run2 (3), Query (v)); }
