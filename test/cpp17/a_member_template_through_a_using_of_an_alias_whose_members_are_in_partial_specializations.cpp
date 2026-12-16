// `typedef Impl<1, B, Ts...> ParentType; using ParentType::Tok;` with Impl
// only declared as a primary, its members in partial specializations
// (the recursive Impl<A, B, T, Ts...> : Impl<A, B, Ts...> down to
// Impl<A, B> : TB). A class derived from a specialization names Tok<...>
// unqualified: pxx looked for Tok in the primary only, found nothing, and
// `num (Tok<const int *>)` read as a comparison. Which specialization the
// arguments select is not known while parsing; any that has Tok tells it
// is a template. llvm TrailingObjects' `using ParentType::OverloadToken;`
// (TableGen Record.h, TrailingObjectsTest; reported by frank).
#include <cstdio>
namespace pt {
struct TB { protected: template <typename T> struct Tok {}; };
template <int A, typename B, typename... Ts> struct Impl;
template <int A, typename B, typename T, typename... Ts> struct Impl<A, B, T, Ts...> : Impl<A, B, Ts...> {};
template <int A, typename B> struct Impl<A, B> : TB {};
template <typename B, typename... Ts> class TO : private Impl<1, B, Ts...> {
  typedef Impl<1, B, Ts...> ParentType;
public:
  using ParentType::Tok;
  template <typename T> int count () const { return static_cast<const B *> (this)->num (TB::Tok<T> ()); }
};
struct D : private TO<D, const int *, const char *> {
  friend TO;
  int num (Tok<const int *>) const { return 3; }
  int num (Tok<const char *>) const { return 5; }
  int go () const { return count<const int *> () * 10 + count<const char *> (); }
};
int run () { D d; std::printf ("%d\n", d.go ()); return 0; }
}
int main () { return pt::run (); }
