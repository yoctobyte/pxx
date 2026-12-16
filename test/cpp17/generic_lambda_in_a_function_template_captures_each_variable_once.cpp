#include <cstdio>
#include <set>
#include <vector>
template <class S1, class S2> int byname(S1 &a, const S2 &s2) {
  auto Pred = [&s2](const auto &E) { return !s2.count(E); };
  int n = 0;
  for (auto &x : a) n += Pred(x);
  return n + (int)sizeof(Pred);
}
template <class S1, class S2> int bydefault(S1 &a, const S2 &s2, int k) {
  auto Pred = [&](const auto &E) { return (int)s2.count(E) * k; };
  auto Copy = [=](const auto &E) { return (int)s2.count(E) + k; };
  int n = 0;
  for (auto &x : a) n += Pred(x) + Copy(x);
  return n * 100 + (int)sizeof(Copy);
}
int main() {
  std::vector<int> a{1, 2, 3, 4}; std::set<int> b{2, 4};
  std::printf("%d %d\n", byname(a, b), bydefault(a, b, 3));
}
