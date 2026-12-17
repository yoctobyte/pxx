// A friend function template declared in a class and defined at namespace
// scope is one template, its parameter written through a typedef of a
// template-id (cs = bcs<char>): the friend's came out the class instance
// and the definition's the template-id, and out (s) was ambiguous between
// the two (fmt's friend output_file (cstring_view, T...), os-test).
#include <cstdio>
#include <string>
namespace ns { inline namespace v11 {
template <typename C> struct bcs { const C *p; bcs (const C *s) : p (s) {} bcs (const std::basic_string<C> &s) : p (s.c_str ()) {} };
using cs = bcs<char>;
struct prm { int k = 0; };
class os {
  int n;
  os (cs c, const prm &k) : n (k.k + (c.p[0] != 0)) {}
 public:
  int get () const { return n; }
  template <typename... T> friend auto out (cs path, T... params) -> os;
};
template <typename... T> inline auto out (cs path, T... params) -> os { prm q; q.k = sizeof... (params); return {path, q}; }
} }
int main () { ns::os o = ns::out (std::string ("x")); std::printf ("%d\n", o.get ()); }
