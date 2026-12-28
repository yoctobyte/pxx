#include <cstdio>
#include <vector>
template <typename D, typename Cat, typename T, typename Diff = long, typename P = T *, typename R = T &>
struct facade { using value_type = T; using reference = R; using pointer = P; };
template <typename D, typename W, typename Cat, typename T, typename Diff = long, typename P = T *, typename R = T &>
struct adaptor : facade<D, Cat, T, Diff, P, R> { W I; adaptor(W w) : I(w) {} };
struct Tag {};
template <typename T, int N> struct LazyVector {
  std::vector<T> Local{T(), T()};
  class iterator : public adaptor<iterator, int, Tag, T, int, T *, T &> {
    LazyVector *Self;
  public:
    iterator(LazyVector *s, int p) : iterator::adaptor(p), Self(s) {}
    typename iterator::reference operator*() const { return Self->Local.begin()[this->I]; }
  };
  iterator begin() { return iterator(this, 0); }
};
int a = 1, b = 2;
void helper(int *p, std::vector<int> &v, int k) { v.push_back(*p + k); }
int main() {
  LazyVector<int *, 2> L; L.Local[0] = &a; L.Local[1] = &b;
  std::vector<int> v;
  auto it = L.begin();
  helper(*it, v, 10);
  std::printf("%d %zu\n", v[0], v.size());
}
