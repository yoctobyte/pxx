// a conditional with a string literal and a class operand whose
// constructor takes `const char (&)[N]`: the literal converts to the
// class before it decays (llvm JSON.cpp's `ErrorMessage.empty () ?
// "invalid JSON contents" : ErrorMessage` with a StringLiteral; as a
// char * the class operand was cast to a pointer, refused by C)
extern "C" int printf (const char *, ...);
#include <cstddef>
#include <string_view>
struct SR {
  const char *p; size_t n;
  constexpr SR (const char *q, size_t m) : p (q), n (m) {}
  SR (const char *q) : p (q), n (__builtin_strlen (q)) {}
  operator std::string_view () const { return std::string_view (p, n); }
  bool empty () const { return n == 0; }
};
struct SL : SR {
  template <size_t N> constexpr SL (const char (&s)[N]) : SR (s, N - 1) {}
};
void out (SR s) { printf ("%.*s|", (int) s.n, s.p); }
int main () {
  SL e (""), m ("msg");
  out (e.empty () ? "invalid JSON contents" : e);
  out (m.empty () ? "invalid JSON contents" : m);
  printf ("\n");
}
