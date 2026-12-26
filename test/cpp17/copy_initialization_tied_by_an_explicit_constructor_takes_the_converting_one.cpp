#include <cstdio>
#include <cstddef>
template <class T> struct MI { virtual ~MI() {} };
template <class T> struct M {
  int k = 0;
  explicit M() {}
  explicit M(const MI<const T &> *impl) : k(1) {}
  template <typename U> explicit M(const MI<U> *impl, int = 0) : k(2) {}
  M(T value) : k(value ? 3 : 4) {}
};
template <class T, class V> M<T> conv(const V &v) { return v; }
int main() {
  M<const int *> a = conv<const int *>(nullptr);
  int x = 1;
  M<const int *> b = conv<const int *>(&x);
  std::printf("%d %d\n", a.k, b.k);
}
