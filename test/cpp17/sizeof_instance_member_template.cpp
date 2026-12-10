// SPDX-License-Identifier: Zlib
// sizeof(T) in a template, with T an instance whose field is another
// instance: Buf<Pair<int, M<int, int>>>. The evaluator instantiated Pair but
// left its field naming the template-id M<int, int>, so the size failed and
// `s[sizeof (T)]` became `s[]`. libstdc++'s __aligned_membuf is that shape:
// a map of maps divided by a zero node size at run time. Output is compared
// with g++.
#include <cstdio>
#include <map>

template <class T> struct Buf { alignas (T) unsigned char s[sizeof (T)]; };
template <class A, class B> struct Pair { A a; B b; };
template <class K, class V> struct M { int n = 0; long w = 0; };
template <class K, class V> struct Holder {
  unsigned long per () const { return 1000 / sizeof (Buf<Pair<const K, V>>); }
};

int main () {
  Holder<int, M<int, int>> h;
  printf ("%zu %zu %lu\n", sizeof (Buf<Pair<int, M<int, int>>>), sizeof (Pair<int, M<int, int>>), h.per ());
  std::map<int, std::map<int, int>> mm;
  mm[1][3] = 4;
  mm[2][5] = 6;
  printf ("%zu %d %d\n", mm.size (), mm[1][3], mm[2][5]);
  return 0;
}
