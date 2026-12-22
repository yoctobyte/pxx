// A generic lambda in a function template capturing an `auto` local: the
// capture is the instance's local, of its deduced type, not the pattern's
// undeduced auto. fmt std.h's variant formatter (`auto out = ctx.out ();
// std::visit ([&] (const auto &v) { out = ...; }, value);`) had no viable
// visit: invoke_result of the lambda had no type (std-test).
#include <cstdio>
#include <type_traits>
struct app { int n = 0; };
template <typename O> O wr (O o) { o.n += 5; return o; }
template <typename F> auto call (F f) -> std::invoke_result_t<F, const int &> { return f (1); }
template <typename C> int g (C c) {
  auto out = app {c};
  call ([&] (const auto &v) { out = wr (out); });
  return out.n;
}
template <typename C> int h (C c) {
  auto out = app {c};
  call ([&] (const int &v) { out = wr (out); });
  return out.n;
}
int main () { std::printf ("%d %d\n", g (1), h (2)); }
