// Overloads taking std::function of different arities, called with a
// lambda: only the one the lambda can be invoked as is viable. The
// constraint is a member class template of std::function<R (Args...)>,
// _Callable<F>; pxx instantiated the partial specialization's pattern
// member once for every enclosing std::function, so the first answer
// stood for all and the call was ambiguous (cmake cmArgumentParser::Bind).
#include <stdio.h>
#include <functional>
#include <type_traits>
struct A {};
int f (std::function<int (A &, const char *)>) { return 2; }
int f (std::function<int (A &, const char *, const char *)>) { return 3; }
template <typename S> struct G;
template <typename R, typename... Args> struct G<R (Args...)> {
  template <typename F> struct Cb : std::is_invocable_r<R, F &, Args...> {};
  template <typename F, typename = std::enable_if_t<Cb<F>::value>> static int h (F) { return 1; }
  template <typename F> static int h (...) { return 0; }
};
int main () {
  auto two = [] (A &, const char *) { return 1; };
  auto three = [] (A &, const char *, const char *) { return 1; };
  printf ("%d %d | %d %d %d %d\n", f (two), f (three), G<int (A &, const char *)>::h<decltype (two)> (two),
          G<int (A &, const char *, const char *)>::h<decltype (two)> (two), G<int (A &, const char *)>::h<decltype (three)> (three),
          G<int (A &, const char *, const char *)>::h<decltype (three)> (three));
}
