// nlohmann/json shapes, each once wrong in pxx:
// 1. decltype (S::f (...)) in an alias template, S a class template's
//    specialization (the detection idiom: has_to_json was false).
// 2. A namespace-scope `const auto &` variable (a customization point
//    object) named in a trailing return type before it was analysed.
// 3. A nested class declared, then a sibling it uses, then its definition.
// 4. A class template holding a std::map of itself through a member alias:
//    laid out while incomplete, it lost members and the map's node its base.
#include <cstdio>
#include <map>
#include <string>
#include <type_traits>
#include <utility>

template<class T> struct t0 { static void f (int) {} static T g () { return T (); } };
template<class S> using r1 = decltype (S::f (1));
template<class S> using r2 = decltype (S::g ());

namespace lib {
  namespace detail {
    struct J { int v = 0; };
    void to_json (J &j, int x) { j.v = x * 2; }
    struct to_json_fn {
      template<typename B, typename T>
      auto operator() (B &j, T &&val) const -> decltype (to_json (j, std::forward<T> (val)), void ()) { return to_json (j, std::forward<T> (val)); }
    };
    template<typename T> struct static_const { static inline constexpr T value {}; };
  }
  inline constexpr const auto &to_json = detail::static_const<detail::to_json_fn>::value;
  struct ser {
    template<typename B, typename U = int>
    static auto to_json (B &j, U &&v) -> decltype (::lib::to_json (j, std::forward<U> (v)), void ()) { ::lib::to_json (j, std::forward<U> (v)); }
  };
  template<class S, class... A> using tj = decltype (S::to_json (std::declval<A> ()...));
  template<class, class S, class... A> struct det : std::false_type {};
  template<class S, class... A> struct det<std::void_t<tj<S, A...>>, S, A...> : std::true_type {};
}

template<class T> struct fwd {
  struct data;
  union jv { T *p; long n; };
  struct data { int t = 0; jv v; };
  data d;
  void rep (const jv &o) { d.v = o; }
};

template<class S = std::string> struct bj {
  using object_t = std::map<S, bj>;
  long n; object_t *object; int k;
};

int main () {
  printf ("%d %d %d\n", (int) std::is_same<r1<t0<int>>, void>::value, (int) std::is_same<r2<t0<long>>, long>::value,
          (int) lib::det<void, lib::ser, lib::detail::J &, int>::value);
  fwd<int> c; fwd<int>::jv w; w.n = 7; c.rep (w);
  bj<> b; b.n = 5; b.k = 6;
  bj<>::object_t m; m["a"].n = 1; m["b"].k = 2; b.object = &m;
  printf ("%ld %d %ld %d %d\n", c.d.v.n, (int) sizeof (bj<>), b.n, b.k, (int) b.object->size ());
}
