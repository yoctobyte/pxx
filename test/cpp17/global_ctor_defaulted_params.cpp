// A namespace-scope object whose default constructor has only defaulted
// parameters is constructed at start-up. pxx took it for constant
// initialization (no constructor callable with no argument but a defaulted
// one -- it only looked for zero parameters), so it stayed zero-filled:
// gcc's `hash_set<rtx> compact_syntax;` (gensupport.cc, hash_set (size_t
// n = 13, ...)) kept a null table and genoutput crashed in contains().
#include <cstdio>
#include <cstdlib>

template <typename T> struct hset {
  T *entries;
  unsigned n;
  hset(unsigned size = 13, bool ggc = false) : n(size) { entries = (T *)calloc(size, sizeof(T)); (void)ggc; }
  bool contains(T v) const { return entries[(unsigned long)v % n] == v; }
  void add(T v) { entries[(unsigned long)v % n] = v; }
};

struct Plain { int v; Plain(int x = 42) : v(x) {} };
struct Two { int v; Two(int a = 40, int b = 2) : v(a + b) {} };
struct OutOfLine { int v; OutOfLine(int x = 7); };
OutOfLine::OutOfLine(int x) : v(x) {}
struct Zero { int v = 0; Zero() = default; };   // stays constant zero-initialized

hset<long> set;
Plain plain;
static Two two;
OutOfLine ool;
Zero zero;
namespace ns { Plain inner(5); Plain dflt; }
struct Holder { static Plain member; };
Plain Holder::member;
template <typename T> struct THolder { static Plain member; };
template <typename T> Plain THolder<T>::member;
inline Plain inl;

int main() {
  std::printf("set n=%u table=%s\n", set.n, set.entries ? "yes" : "null");
  set.add(40);
  std::printf("contains 40=%d 41=%d\n", set.contains(40), set.contains(41));
  std::printf("plain=%d two=%d ool=%d zero=%d inner=%d dflt=%d\n", plain.v, two.v, ool.v, zero.v, ns::inner.v, ns::dflt.v);
  std::printf("static member=%d template member=%d inline=%d\n", Holder::member.v, THolder<int>::member.v, inl.v);
  return 0;
}
