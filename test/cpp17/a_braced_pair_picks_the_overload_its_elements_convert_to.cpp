// {a, b} to std::pair<unsigned, X> or std::pair<unsigned, Y>, b a Y: only
// the second pair can be built. Three gaps made both viable:
// - pair's deprecated `pair (U1 &&, __zero_as_null_pointer_constant, ...)`
//   (a template with a C-style `...`) was taken to fit any list;
// - a nested braced element was not checked against the element type of
//   an initializer_list constructor, nor against a `const T &` parameter
//   (llvm ArrayRef's initializer_list and OneElt constructors).
// llvm Attributes.cpp: AttributeList::get (C, {{Index, AttributeSet::get
// (C, B)}}) was ambiguous.
#include <cstdio>
#include <initializer_list>
#include <utility>
template <class T> struct AR {
  const T *p; size_t n;
  AR(const T &one) : p(&one), n(1) {}
  AR(std::initializer_list<T> l) : p(l.begin()), n(l.size()) {}
};
struct Attr { int k; };
struct ASet { int k; static ASet get(int v) { return ASet{v}; } };
struct L {
  static int get(int, AR<std::pair<unsigned, Attr>>) { return 1; }
  static int get(int, AR<std::pair<unsigned, ASet>> a) { return 2 + a.p[0].second.k; }
  static int one(std::pair<unsigned, Attr>) { return 1; }
  static int one(std::pair<unsigned, ASet> a) { return 4 + a.second.k; }
};
int main() {
  unsigned I = 3;
  ASet q{6};
  std::printf("%d %d\n", L::get(0, {{I, ASet::get(5)}}), L::one({I, q}));
}
