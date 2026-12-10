// SPDX-License-Identifier: Zlib
// A braced list tries the initializer-list constructor first only when it is
// viable: every element converts to E ([over.match.list]). Otherwise all the
// constructors, with the elements as arguments. gcc lto-partition.cc builds a
// vector<int> member from `{it + begin, it + end}`. Output is compared with g++.
#include <cstdio>
#include <initializer_list>
#include <vector>

typedef std::vector<int>::iterator I;
struct R2 {
  int how; size_t n;
  R2 (std::initializer_list<int> l) : how (1), n (l.size ()) {}
  R2 (I x, I y) : how (2), n (y - x) {}
};
struct P { int *x; std::vector<int> v; P (int *q, std::vector<int> w) : x (q), v (w) {} };

int main () {
  std::vector<int> g {1, 2, 3, 4, 5};
  size_t b = 1, e = 4;
  auto it = g.begin ();
  std::vector<int> r1 {it + b, it + e};
  std::vector<int> r2 = {it + b, it + e};
  auto r3 = std::vector<int> {it + b, it + e};
  R2 a {it + b, it + e};
  R2 c = {7, 8, 9};
  R2 c2 {7, 8};
  P p (nullptr, {it + b, it + e});
  printf ("%zu %d %zu %zu\n", r1.size (), r1[0], r2.size (), r3.size ());
  printf ("%d %zu %d %zu %d %zu %zu\n", a.how, a.n, c.how, c.n, c2.how, c2.n, p.v.size ());
  return 0;
}
