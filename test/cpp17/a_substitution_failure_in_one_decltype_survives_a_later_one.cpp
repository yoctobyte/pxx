// Two decltype operands in one template's default argument, the first
// ill-formed under the arguments (`C::data ()` for a class without one),
// the second fine: analysing the second cleared the first's substitution
// failure, and the constructor template stayed viable. llvm ArrayRef's
// `ArrayRef (const C &)` (conjunction_v<is_convertible<decltype (c.data
// ()) *, ...>, is_integral<decltype (c.size ())>>) was then chosen for a
// cl::list, whose body had no data (): "`list` has no member `data`"
// (TableGen Main.cpp; ArrayRef.h:100).
#include <cstdio>
#include <vector>
#include <string>
#include <type_traits>
#include <utility>
template <class T> struct AR {
  const T *D = nullptr; unsigned L = 0;
  AR () = default;
  AR (const std::vector<T> &v) : D (v.data ()), L (v.size ()) {}
  template <typename C, typename = std::enable_if_t<std::conjunction_v<std::is_convertible<decltype (std::declval<const C &> ().data ()) *, const T *const *>,
                                                                      std::is_integral<decltype (std::declval<const C &> ().size ())>>, void>>
  constexpr AR (const C &V) : D (V.data ()), L (V.size ()) {}
};
template <class D, class S> struct LS;
template <class D> struct LS<D, bool> {
  std::vector<D> Storage;
  unsigned size () const { return Storage.size (); }
  operator std::vector<D> & () { return Storage; }
  operator AR<D> () const { return Storage; }
  std::vector<D> *operator& () { return &Storage; }
};
template <class D, class S = bool> struct list : LS<D, S> { int x = 0; };
static list<std::string> Inc;
struct SM { std::vector<std::string> v; void set (const std::vector<std::string> &d) { v = d; } };
template <class C, class = std::enable_if_t<std::is_same<decltype (std::declval<const C &> ().data ()), decltype (std::declval<const C &> ().size ())>::value>>
int probe (const C &) { return 1; }
int probe (...) { return 0; }
int main () { Inc.Storage.push_back ("a"); SM s; s.set (Inc); AR<std::string> a = Inc; std::printf ("%zu %u %d\n", s.v.size (), a.L, probe (Inc)); }
