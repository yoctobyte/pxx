#include <cstdio>
#include <functional>
#include <utility>
#include <type_traits>
template <class V> int g(V &&v) { return std::is_pointer<std::remove_reference_t<V>>::value ? 1 : 2; }
template <class V> int h(V v) { return 3; }
template <class T> struct H { T v; };
template <class T> struct W { T *p; };
W<H<long>(int)> f(int) { return {nullptr}; }
std::function<H<long>(int)> e(int k) { return [k](int x) { return H<long>{(long)(k + x)}; }; }
using Op = std::function<H<long>(int)> (*)(int);
int main() {
  std::pair<const char *, Op> p("e", e);
  std::printf("%d %d %d %d %ld\n", g(&f), g(f), h(f), g(e), p.second(3)(4).v);
}
