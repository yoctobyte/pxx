// A braced list holding one object of the class itself initializes from it
// ([dcl.init.list]/3.2): std::vector<T> v (n, { T (x) }) had no viable
// vector (size_type, const T &), the implicit copy constructor not being
// among the declared ones (cmake's cmInstallCommand). A prvalue element
// is used directly, so a move-only class works; an initializer_list
// overload still wins for { T (x) }.
#include <stdio.h>
#include <initializer_list>
#include <memory>
#include <vector>
struct T { int v; T (int x) : v (x) {} };
static int f (T t) { return t.v; }
static int f (std::initializer_list<T> l) { return 100 + (int) l.size (); }
struct M { std::unique_ptr<int> p; M (int x) : p (new int (x)) {} };
static int g (M m) { return *m.p; }
#include <string>
struct Base { std::string comp; Base (std::string c) : comp (std::move (c)) {} virtual ~Base () = default; };
struct FS : Base { FS (std::string c) : Base (std::move (c)) {} std::string fs; };
int main () {
  std::vector<FS> fsv (3, { FS ("cmp") });
  printf ("%zu %s\n", fsv.size (), fsv[2].comp.c_str ());
  std::vector<T> a{ T (1) };
  printf ("%d %d %zu %d\n", f ({ T (5) }), f ({ T (1), T (2) }), a.size (), g ({ M (9) }));
}
