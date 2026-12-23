// Two fmt bugs behind std::map printing {"a"1} (fmt::print ("{}", m)):
// - a class template's `static constexpr Char value[] = {C...}` over a char
//   pack (fmt's string_literal<Char, ':', ' '>) had zeros: the substituted
//   literal took CtAVal, 0 for a char argument, not the literal's value;
// - an aggregate member initialized from `T {}` of an empty class with a
//   conversion operator (format_tuple_element {0, ctx, string_literal{}})
//   took `T {}`, already a list typed T, as braces around the member's
//   own initializer: a zero.
#include <cstdio>
#include <cstddef>

struct sv {
  const char *p; size_t n;
  constexpr sv () : p (nullptr), n (0) {}
  constexpr sv (const char *s, size_t k) : p (s), n (k) {}
};
template <typename Char, Char... C> struct lit {
  static constexpr Char value[sizeof... (C)] = {C...};
  constexpr operator sv () const { return {value, sizeof... (C)}; }
};
template <char... C> struct str { static constexpr char value[sizeof... (C) + 1] = {C..., 0}; };
template <int... N> struct nums { static constexpr int value[sizeof... (N)] = {N...}; };
struct seven { operator int () const { return 7; } };
struct holder { int z; operator int () const { return z; } };
struct Ctx { int z; };
template <typename C> struct elem { int i; C &ctx; sv sep; };
struct plain { int i; sv sep; };
struct pi { int i; int k; };
struct arr { int a[2]; };

int main () {
  std::printf ("[%c%c] [%s] [%d %d]\n", lit<char, 'a', 'b'>::value[0], lit<char, 'a', 'b'>::value[1],
               str<'h', 'i'>::value, nums<4, 5>::value[0], nums<4, 5>::value[1]);
  Ctx c {5};
  elem<Ctx> e {0, c, lit<char, ':', ' '>{}};
  plain q {1, lit<char, '-', '>'>{}};
  sv d = lit<char, ',', ' '>{};
  std::printf ("[%.*s] [%.*s] [%.*s] %d\n", (int) e.sep.n, e.sep.p, (int) q.sep.n, q.sep.p, (int) d.n, d.p, e.ctx.z);
  pi r {1, seven {}};
  pi s {2, holder {9}};
  arr t {{seven {}, holder {3}}};
  pi u {3, {4}};
  std::printf ("%d %d %d %d %d\n", r.k, s.k, t.a[0], t.a[1], u.k);
  return 0;
}
