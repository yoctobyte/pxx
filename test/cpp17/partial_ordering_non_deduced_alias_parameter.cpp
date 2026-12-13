// partial ordering: a parameter in a non-deduced context (an alias of a
// dependent member type, __type_identity_t<...>) is a unique type, so
// f(sv<T>, sv<T>) is more specialized than f(sv<T>, identity_t<sv<T>>).
// libstdc++'s string_view operator== against a class derived from
// string_view was ambiguous (cmake's `value == "NOTFOUND"_s`)
#include <cstdio>
#include <string_view>
template <class T> struct Id { using type = T; };
template <class T> using id_t = typename Id<T>::type;
template <class C> struct V { C c; };
template <class C> int f(V<C>, V<C>) { return 1; }
template <class C> int f(V<C>, id_t<V<C>>) { return 2; }
template <class C> int f(id_t<V<C>>, V<C>) { return 3; }
struct DV : V<char> { };
struct ssv : std::string_view { ssv(std::string_view v) : std::string_view(v) {} };
int main() {
  V<char> a{'x'}; DV b; b.c = 'y';
  std::printf("%d %d %d\n", f(a, a), f(a, b), f(b, a));
  std::string_view s("NOTFOUND");
  ssv t(std::string_view("NOTFOUND"));
  std::printf("%d %d %d\n", (int)(s == t), (int)(t == s), (int)(s != t));
  return 0;
}
