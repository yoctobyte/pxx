// A string literal inside a dependent signature is part of the mangled name: a
// braced const char[N], tlA3_KcL..97EL..98EE. Its text was pasted into the C name.
#include <cstdio>
struct P { int v; P(const char *, int v) : v(v) {} P(int v) : v(v) {} };
template <typename... T> struct L { int n = sizeof...(T); };
template <int... I> struct Seq {};
template <int... I> L<decltype(P("", int(I)))...> ps(Seq<I...>) { return {}; }
int f(const char *s, long n) { return s[0] + n; }
template <typename T> decltype(f("a\0b", sizeof(T))) a2(T) { return f("a\0b", sizeof(T)); }
template <typename T> decltype(f("\xff\n", sizeof(T))) a4(T) { return 4; }
template <typename T> decltype(f("abc" + 1, sizeof(T))) a8(T) { return 8; }
template <typename T> decltype("abc"[sizeof(T)]) a9(T) { return "x"[0]; }
int main() { printf("%d %d %d %d %c\n", ps(Seq<1, 2, 3>()).n, a2(1), a4(1), a8(1), a9(1)); }
