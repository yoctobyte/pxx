// using TO::get; in a class derived from the class template instance
// TO<C1, short> names the instance's overloads (the injected class name of
// the base), templated and not, const and not: llvm TrailingObjects'
// `using TrailingObjects::getTrailingObjects;` and getTrailingObjects ().
#include <cstdio>
#include <tuple>
template <class Base, class... Ts> class TO {
protected:
  template <class T> const T *get() const { return nullptr; }
  template <class T> T *get() { return nullptr; }
  using First = typename std::tuple_element_t<0, std::tuple<Ts...>>;
  const First *get() const { std::printf("const\n"); return nullptr; }
  First *get() { std::printf("nonconst\n"); return nullptr; }
  int get(unsigned n) const { std::printf("n\n"); return 0; }
};
class C1 final : private TO<C1, short> {
  friend TO;
public:
  C1() { short *p = get(); (void)p; }
  void f() const { const short *p = get(); (void)p; get(3u); }
  using TO::get;
};
int main() { C1 c; c.f(); }
