#include <cstdio>
#include <vector>
// a class template over const T whose signatures name std::vector<T> by
// value: no vector<const unsigned char> is made, so its value_type
// assertion is not checked
template <class T> struct Ref {
  const T *p = nullptr;
  unsigned n = 0;
  Ref() = default;
  template <class A> Ref(const std::vector<T, A> &v) : p(v.data()), n(unsigned(v.size())) {}
  std::vector<T> vec() const { return std::vector<T>(p, p + n); }
  operator std::vector<T>() const { return vec(); }
};
int main() {
  Ref<const unsigned char> r;
  std::printf("%u\n", r.n);
}
