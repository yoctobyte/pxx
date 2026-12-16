// An overload set reached through `using PT::get;` whose base holds its
// own `using PT::get;` plus two overloads (const and non-const), as llvm
// TrailingObjectsImpl recurses: only the using's own target and its
// shadow chain were collected, not the overloads a nested using brought,
// so the const overload of the deepest base was missing: "no viable
// function for a call to getTrailingObjectsImpl" (TrailingObjects.h:295).
#include <cstdio>
#include <cstddef>
namespace in {
struct TB { protected: template <typename T> struct Tok {}; };
template <typename F, typename... R> struct ACH { enum { A = alignof (F) > ACH<R...>::A ? alignof (F) : ACH<R...>::A }; };
template <typename F> struct ACH<F> { enum { A = alignof (F) }; };
template <int Al, typename B, typename Top, typename Prev, typename... M> class Impl {};
template <int Al, typename B, typename Top, typename Prev, typename Next, typename... M>
class Impl<Al, B, Top, Prev, Next, M...> : public Impl<Al, B, Top, Next, M...> {
  typedef Impl<Al, B, Top, Next, M...> PT;
protected:
  using PT::get;
  static const Next *get (const B *o, TB::Tok<Next>) { return reinterpret_cast<const Next *> (Top::get (o, TB::Tok<Prev> ()) + 1); }
  static Next *get (B *o, TB::Tok<Next>) { return reinterpret_cast<Next *> (Top::get (o, TB::Tok<Prev> ()) + 1); }
};
template <int Al, typename B, typename Top, typename Prev> class alignas (Al) Impl<Al, B, Top, Prev> : public TB {
protected:
  static void get ();
};
}
template <typename B, typename... T>
class TO : private in::Impl<in::ACH<T...>::A, B, TO<B, T...>, B, T...> {
  template <int A, typename BB, typename TT, typename P, typename... M> friend class in::Impl;
  typedef in::Impl<in::ACH<T...>::A, B, TO<B, T...>, B, T...> PT;
  using TBase = in::TB;
  using PT::get;
  static const B *get (const B *o, TBase::Tok<B>) { return o; }
  static B *get (B *o, TBase::Tok<B>) { return o; }
public:
  template <typename X> const X *g () const { return this->get (static_cast<const B *> (this), TBase::Tok<X> ()); }
};
class C1 final : private TO<C1, short, double> {
  friend TO;
public:
  long go () const { return (const char *) g<double> () - (const char *) this; }
};
int main () { alignas (8) char buf[64] = {}; std::printf ("%ld\n", reinterpret_cast<C1 *> (buf)->go ()); }
