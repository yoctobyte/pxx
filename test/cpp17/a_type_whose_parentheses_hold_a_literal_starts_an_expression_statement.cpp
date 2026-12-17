// A statement T (n::sv ("x", 1)); is an expression: a type whose
// parentheses hold a literal is a functional cast, never a parameter
// list. It was taken for a declaration: "expected a declarator" (fmt
// format-test's EXPECT_THROW_MSG (utf8_to_utf16 (fmt::string_view ("x", 1)), ...)).
#include <cstdio>
namespace n { struct sv { const char *p; int k; sv (const char *s, int q) : p (s), k (q) {} };
struct T { static int c; T (sv s) { c += s.k; } T (const char *) { c += 100; } }; int T::c = 0; }
int main () {
  n::T ("abc");
  n::T (n::sv ("x", 1));
  n::T (n::sv ("y", 2)), n::T::c += 10;
  std::printf ("%d\n", n::T::c);
}
