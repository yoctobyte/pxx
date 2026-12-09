// 1. A variable template-id as a template argument under substitution
//    (isi<U>, std::__and_v<...>) evaluates: it was always false, so
//    S<isi<U>>::v and enable_if SFINAE silently chose wrong.
// 2. A constructor template of a member class template of a class
//    template (std::_Optional_payload_base<T>::_Storage<U>) is
//    instantiated: the instance was taken for a template, and only its
//    prototype was emitted.
// 3. A redeclaration test told value template arguments apart only by
//    their value (enable_if<isi<U>, bool> == enable_if<isf<U>, bool>).
#include <stdio.h>
#include <type_traits>
#include <utility>
#include <optional>

template <class T> constexpr bool isi = std::is_integral<T>::value;
template <class T> constexpr bool isf = std::is_floating_point<T>::value;
template <class... B> constexpr bool allv = (B::value && ...);
template <bool B> struct S { static const int v = B ? 1 : 2; };

template <class U> int h(U) { return S<isi<U>>::v; }
template <class U> int h2(U) { return S<std::__and_v<std::is_integral<U>>>::v; }
template <class U> int h3(U) { return S<allv<std::is_integral<U>>>::v; }

template <class U, std::enable_if_t<isi<U>, bool> = true> int f(U) { return 1; }
template <class U, std::enable_if_t<isf<U>, bool> = true> int f(U) { return 2; }

template <class U, class = std::enable_if_t<isi<U>>> int g(U) { return 1; }
int g(...) { return 2; }

template <class... C> using Req = std::enable_if_t<std::__and_v<C...>, bool>;
template <class U, Req<std::is_integral<U>> = true> int k(U) { return 1; }
template <class U, Req<std::is_floating_point<U>> = true> int k(U) { return 2; }

struct ip {};
template <class T> struct base {
  template <class U, bool = true> union St {
    constexpr St() : e() {}
    template <class... A> constexpr St(ip, A &&...a) : v(std::forward<A>(a)...) {}
    struct E {} e;
    U v;
  };
  St<T> s;
  base(int x) : s(ip(), std::move(x)) {}
};

static std::optional<int> half(int x) { if (x % 2) return std::nullopt; return x / 2; }

int main() {
  printf("%d %d %d %d %d %d\n", h(1), h(1.0), h2(1), h2(1.0), h3(1), h3(1.0));
  printf("%d %d %d %d %d %d\n", f(1), f(1.0), g(1), g(1.0), k(1), k(1.0));
  base<int> b(7);
  auto a = half(8), c = half(3);
  printf("%d %d %d %d\n", b.s.v, (int)a.has_value(), *a, c.value_or(-1));
  return 0;
}
