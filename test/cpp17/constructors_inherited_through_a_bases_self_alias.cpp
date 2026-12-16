#include <cstdio>
#include <vector>
template <class D, class It> struct adaptor { It I; adaptor() = default; explicit adaptor(It i) : I(i) {} };
template <class D, class It, class R> class mbase : public adaptor<D, It> {
public:
  using BaseT = mbase;
  mbase(It U) : mbase::adaptor(U) {}
  R operator*() const { return static_cast<const D &>(*this).mapElement(*this->I); }
};
template <class It> struct twice : mbase<twice<It>, It, int> {
  using BaseT = typename twice::mbase;
  using BaseT::BaseT;
  int mapElement(int x) const { return x * 2; }
};
int main() {
  struct Custom : public mbase<Custom, std::vector<int>::iterator, int> {
    using BaseT::BaseT;
    int mapElement(int X) const { return X + 1; }
  };
  std::vector<int> V({4});
  Custom I(V.begin());
  twice<std::vector<int>::iterator> T(V.begin());
  std::printf("%d %d\n", *I, *T);
}
