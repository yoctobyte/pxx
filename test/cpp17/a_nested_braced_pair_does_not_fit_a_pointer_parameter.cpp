// get ({{9, a}, {7u, b}}) with get (AR<pair<unsigned, At>>) and get (AR<pair
// <unsigned, AS>>): AR's (const T *, size_t) constructor cannot take two
// pairs, a pointer taking a braced list of at most one element. It was
// taken to fit, and the call was ambiguous (llvm Intrinsics.cpp's
// AttributeList::get).
#include <cstdio>
#include <cstddef>
#include <utility>
#include <initializer_list>
struct At { int v; }; struct AS { int s; };
template <typename T> struct AR {
  const T *D; size_t N;
  AR(const T &One) : D(&One), N(1) {}
  AR(const T *d, size_t n) : D(d), N(n) {}
  AR(const T *b, const T *e) : D(b), N(e - b) {}
  AR(const std::initializer_list<T> &l) : D(l.begin()), N(l.size()) {}
};
int get(AR<std::pair<unsigned, At>> a) { return 100 + (int)a.N; }
int get(AR<std::pair<unsigned, AS>> a) { return 200 + (int)a.N + a.D[1].second.s; }
int main() { AS a{1}, b{2}; std::printf("%d\n", get({{9, a}, {7u, b}})); }
