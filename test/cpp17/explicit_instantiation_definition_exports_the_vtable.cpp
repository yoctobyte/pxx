#include <cstdio>
template <class T> struct Opt {
  T v;
  template <class U> Opt(U x) : v(x) {}
  virtual ~Opt() {}
  virtual int get() const { return (int)v * 2; }
};
extern template struct Opt<int>;
template struct Opt<int>;
int main() { Opt<int> o(4); Opt<int> *p = &o; std::printf("%d\n", p->get()); }
