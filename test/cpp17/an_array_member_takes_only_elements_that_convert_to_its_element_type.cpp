// An aggregate's array member of scalars takes a braced element that fits
// the array, or plain elements by brace elision, each converting to the
// element type. std::array<unsigned, 4> was viable from {s} with s a class
// that converts to nothing, and the call was ambiguous with the overload
// that does take it (clang CodeGenFunction's EmitX86CpuSupports ({Arch})).
#include <array>
#include <cstdio>
#include <initializer_list>

struct SR { const char *p; SR(const char *s) : p(s) {} };
template <class T> struct AR {
  size_t n;
  AR(const T &) : n(1) {}
  AR(std::initializer_list<T> l) : n(l.size()) {}
};
struct CE;
int f(std::array<unsigned, 4>) { return 1; }
int f(AR<SR> a) { return 10 + (int)a.n; }
int f(const CE *) { return 3; }

struct P { int a[2]; int b; };
int g(P p) { return p.a[0] + p.a[1] * 10 + p.b * 100; }
int g(const char *) { return -1; }

int h(std::array<int, 3> a) { return a[0] + a[1] + a[2]; }
int h(SR) { return -2; }

int main() {
  SR s("x");
  std::printf("%d %d\n", f({s}), f({s, s}));
  std::printf("%d %d\n", g({1, 2, 3}), g({{4, 5}, 6}));
  std::printf("%d %d\n", h({1, 2, 3}), h({{7, 8}}));
}
