// sizeof (L::m) in a default template argument, L neither a class nor an
// enumeration, fails the substitution: L has no members at all. fmt's
// locale_ref (const Locale &) with FMT_ENABLE_IF (sizeof (Locale::collate)
// != 0) stayed a converting constructor from const char[2] and int, so a
// call taking locale_ref or const char * was ambiguous.
#include <cstdio>
#include <type_traits>
struct S { static const int collate = 1; };
enum E { collate };
template <typename L, typename std::enable_if<(sizeof (L::collate) != 0), int>::type = 0> int f (const L &) { return 1; }
int f (...) { return 0; }
namespace fm {
template <bool B, typename T = void> using enable_if_t = typename std::enable_if<B, T>::type;
class lr {
  const void *p;
 public:
  constexpr lr () : p (nullptr) {}
  template <typename L, fm::enable_if_t<(sizeof (L::collate) != 0), int> = 0>
  lr (const L &loc) : p (&loc) {}
  bool on () const { return p != nullptr; }
};
inline int pick (lr, int) { return 10; }
inline int pick (const char *, long) { return 20; }
}
int main () {
  S s; int a[2]; double d = 0;
  fm::lr r (s);
  std::printf ("%d %d %d %d %d %d %d %d\n", f (s), f (3), f (a), f (d), f (collate), (int) r.on (), fm::pick ("x", 0),
               (int) std::is_convertible<int, fm::lr>::value + (int) std::is_convertible<S, fm::lr>::value * 2);
}
