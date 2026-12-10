// X<> (an empty argument list) and X (the injected name, X<its own
// parameters>) interned as one type, so once the primary named itself in
// its body, std::tuple<> was the dependent injected tuple: never a class
// (std::map::operator[] forwards a tuple<>). And `sp<int> s (tag<char> (), 5)`
// is a variable: a literal element makes the parentheses an initializer.
#include <stdio.h>
#include <utility>
#include <tuple>
namespace n { template <class... T> struct bx { int k = 3; bx &self () { return *this; } }; template <> struct bx<> { int k = 5; }; }
template <class A> struct tag { };
template <class T> struct sp { int n = 0; template <class... X> sp (X... x) : n ((int) sizeof... (x)) { } };
template <class V, bool B> struct hv { };
struct hc { int code (const hv<int, false> &) const { return 7; } };
int main () {
  n::bx<> b; n::bx<> &rb = std::forward<n::bx<> &> (b);
  std::tuple<> t; std::tuple<> &rt = std::forward<std::tuple<> &> (t); t.swap (rt);
  sp<int> s (tag<char> (), 5); hc h; hv<int, false> v;
  printf ("%d %d %d %d\n", rb.k, (int) (&rt == &t), s.n, h.code (v));
}
