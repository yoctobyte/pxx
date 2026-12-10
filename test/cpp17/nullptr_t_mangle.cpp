// decltype(nullptr) (std::nullptr_t) in a signature mangles as Dn: a member
// template constructor of a class template instance taking nullptr_t
// (unique_ptr's) was ...EEDt1?E, a stray E in the C (gcc
// diagnostic-format-json.cc, analyzer/infinite-loop.cc).
#include <stdio.h>
#include <memory>
#include <cstddef>
struct O { int v = 4; };
template <class T> struct U {
  T *p;
  template <class D = int, class = void> U (decltype (nullptr)) : p (0) {}
  U (T *q) : p (q) {}
};
static std::unique_ptr<O> none () { return nullptr; }
static int f (std::nullptr_t) { return 7; }
int main () {
  std::unique_ptr<O> a = none ();
  std::unique_ptr<O> b (nullptr);
  U<O> u (nullptr);
  printf ("%d %d %d %d\n", a ? 1 : 0, b ? 1 : 0, u.p ? 1 : 0, f (nullptr));
  return 0;
}
