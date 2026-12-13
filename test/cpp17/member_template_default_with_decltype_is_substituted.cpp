// A member template's type-parameter default that names no member of the
// enclosing class is substituted under the deduced arguments, as a
// namespace-scope template's is. pxx left it deferred: llvm ArrayRef's
// converting `template <typename C, typename = enable_if_t<conjunction_v<
// is_convertible<decltype(std::declval<const C &>().data()) *, const T *const *>,
// ...>>> ArrayRef(const C &)` never failed, so a SmallVector<StringRef>
// converted to both ArrayRef<StringRef> and ArrayRef<const char *>
// (Program.cpp's commandLineFitsWithinSystemLimits was ambiguous).
#include <stddef.h>
#include <stdio.h>
#include <type_traits>
#include <utility>
struct SR { const char *p; SR (const char *q) : p (q) {} };
template <typename T> struct Vec {
  T *d = nullptr;
  size_t n = 0;
  T *data () const { return d; }
  size_t size () const { return n; }
};
template <typename T> struct AR {
  AR () = default;
  template <typename C, typename = std::enable_if_t<std::conjunction_v<
      std::is_convertible<decltype (std::declval<const C &> ().data ()) *, const T *const *>,
      std::is_integral<decltype (std::declval<const C &> ().size ())>>, void>>
  AR (const C &) {}
};
static int fits (AR<SR>) { return 1; }
static int fits (AR<const char *>) { return 2; }
struct S {
  template <typename C, typename D = decltype (std::declval<C> ().data ())>
  static int k () { return (int) std::is_same<D, SR *>::value * 10 + (int) std::is_same<D, int>::value; }
  template <typename C, typename D = decltype (std::declval<C> ())>
  static int k2 () { return (int) std::is_same<D, C &&>::value; }
};
int main () {
  Vec<SR> v;
  Vec<const char *> w;
  printf ("%d %d %d %d\n", fits (v), fits (w), S::k<Vec<SR>> (), S::k2<Vec<SR>> ());
}
