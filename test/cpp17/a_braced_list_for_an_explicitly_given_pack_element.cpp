#include <cstdio>
#include <memory>
#include <set>
#include <string>
// a braced list for a parameter whose pack is given explicitly
// (std::make_unique<std::set<S>, std::set<S>> ({"a", "b"}), clang
// UnsafeBufferUsage.cpp's PredefinedNames): "no viable function"
struct L { int v; L(std::initializer_list<int> l) : v((int)l.size()) {} };
template <typename... A> int mk(A &&... a) { return (int)sizeof...(A) * 100 + (int)(sizeof(a) + ...); }
int main() {
  std::printf("%d %d\n", mk<L>({1, 2}, 5L), mk<L, L>({1}, {2, 3}));
  auto p = std::make_unique<std::set<std::string>, std::set<std::string>>({"atof", "atoi", "atof"});
  auto q = std::make_unique<std::set<int>, std::set<int>>({3, 1, 2});
  std::printf("%zu %zu %d\n", p->size(), q->size(), *q->begin());
}
