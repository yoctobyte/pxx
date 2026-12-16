// A member template brought in by `using Impl<B, Ts...>::Tok;` in a class
// template, named unqualified in a concrete class derived from one of its
// specializations: `Tok<int>` is a template-id. pxx searched the
// primary's members for the not yet instantiated specialization, and the
// primary's using has no target there, so Tok was neither type nor
// template and `num (Tok<int>)` read as a comparison. llvm
// TrailingObjects' `using ParentType::OverloadToken;` with TableGen
// Record.h's `numTrailingObjects (OverloadToken<const Init *>)` (frank).
#include <cstdio>
namespace ut {
struct TB { protected: template <typename T> struct Tok {}; };
template <typename B, typename... Ts> struct Impl : TB {};
template <typename B, typename... Ts> class TO : private Impl<B, Ts...> {
  using P = Impl<B, Ts...>;
public:
  using P::Tok;
  template <typename T> int count () const { return static_cast<const B *> (this)->num (TB::Tok<T> ()); }
};
struct D : private TO<D, int, char> {
  friend TO;
  int num (Tok<int>) const { return 3; }
  int num (Tok<char>) const { return 5; }
  int go () const { return count<int> () * 10 + count<char> (); }
};
template <typename B> struct Impl2 { template <typename T> struct Tok { int v = sizeof (T); }; };
template <typename B> struct TU2 : Impl2<B> { using Impl2<B>::Tok; };
template <typename B> struct TU4 : Impl2<B> { };
struct E2 : TU2<int> { int f () { Tok<long> a; return a.v; } };
struct E4 : TU4<int> { int f () { Tok<short> a; return a.v; } };
int run () { D d; std::printf ("%d %d %d\n", d.go (), E2 ().f (), E4 ().f ()); return 0; }
}
int main () { return ut::run (); }
