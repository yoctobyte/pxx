// A pointer to a concrete template-id as a template argument is the
// pointer to its instance: Fn<int, V<int> *> kept V<int> as written, and
// std::forward<A> (a) in the handler had no viable candidate
// (std::function<bool (std::string *)>, cmake's cmSystemTools).
#include <stdio.h>
#include <utility>
template <class T> struct V { T t; };
template <class S, class F> struct H;
template <class R, class... A, class F> struct H<R (A...), F> {
  static R call (const void *f, A &&... a) { return (*(const F *) f) (std::forward<A> (a)...); }
};
template <class R, class... A> struct Fn {
  template <class F> static R mk (const F &f, A... a) { return H<R (A...), F>::call (&f, std::forward<A> (a)...); }
};

#include <functional>
#include <string>
int main () {
  V<int> v{ 7 }; std::string s = "s";
  auto l = [] (V<int> *q) { return q->t; };
  std::function<bool (std::string *)> e = [] (std::string *m) { *m += "e"; return true; };
  std::function<int (V<int> *)> f = l;
  bool r = e (&s);
  printf ("%d %d %d %s\n", Fn<int, V<int> *>::mk (l, &v), f (&v), r, s.c_str ());
}
