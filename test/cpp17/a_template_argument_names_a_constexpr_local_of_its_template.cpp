// a constexpr local of a template body as a template argument, when its
// initializer needs sema (a call taking a class value): it was silently 0
#include <cstdio>
#include <cstddef>
struct sv { const char *p; size_t n; constexpr size_t size () const { return n; } constexpr char operator[] (size_t i) const { return p[i]; } };
struct CS { using char_type = char; constexpr explicit operator sv () const { return sv {"ab{}", 4}; } };
template <typename Char> struct cu { Char value; };
template <typename Char> constexpr size_t ptext (sv s, size_t pos) { for (size_t n = s.size (); pos != n; ++pos) if (s[pos] == 123) break; return pos; }
constexpr size_t brace (sv s, size_t pos) { for (size_t n = s.size (); pos != n; ++pos) if (s[pos] == 123) break; return pos; }
template <size_t E, typename T, typename S> constexpr int tl (T, S) { return E; }
template <size_t E> struct box { static constexpr size_t v = E; };
template <size_t P> int plain () { constexpr auto end = brace (sv {"ab{}", 4}, P + 1); return tl<end> (1, 2) * 100 + tl<end + P + 3> (1, 2) * 10 + (int) box<end>::v; }
template <size_t P, typename S> int conv (S f) {
  using C = typename S::char_type;
  constexpr auto str = sv (f);
  constexpr auto end = ptext<char> (str, P + 1);
  if constexpr (end - P > 1) return tl<end> (cu<C> {str[P]}, f);
  else return 9;
}
int main () { std::printf ("%d %d %d %d\n", plain<0> (), plain<1> (), conv<0> (CS ()), conv<1> (CS ())); }
