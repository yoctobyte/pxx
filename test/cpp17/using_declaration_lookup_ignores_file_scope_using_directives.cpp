// An unqualified call that ordinary lookup resolves to a using-declaration
// (`using std::begin;` in llvm ADL.h's adl_detail) sees only the
// using-directives between the use and that declaration's scope, not
// those of every enclosing scope up to the target's namespace. With
// `using namespace yaml;` at file scope, the walk ran to the file scope,
// added yaml's generic begin(C &), and llvm::append_range's adl_begin
// found begin ambiguous (YAMLParser.cpp escape, YAMLTraits.cpp).
#include <stdio.h>
#include <utility>
namespace stdx {
template <class T> auto begin (T &c) -> decltype (c.begin ()) { return c.begin (); }
}
namespace lib {
namespace det {
using stdx::begin;
template <class R> auto begin_impl (R &&r) -> decltype (begin (std::forward<R> (r))) {
  return begin (std::forward<R> (r));
}
}
template <class R> auto adl_begin (R &&r) -> decltype (det::begin_impl (std::forward<R> (r))) {
  return det::begin_impl (std::forward<R> (r));
}
template <class C, class R> int first_plus (C &c, R &r) { return c + *adl_begin (r); }
namespace yaml {
template <class C> typename C::iterator begin (C &c) { return typename C::iterator (); }
}
}
namespace other {
struct V {
  using iterator = int *;
  int a[3] = {4, 5, 6};
  int *begin () { return a; }
};
}
using namespace lib;
using namespace yaml;
int use (other::V &v) { int c = 10; return lib::first_plus (c, v); }
int main () {
  other::V v;
  printf ("%d %d\n", use (v), *adl_begin (v));
}
