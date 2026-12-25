// A constexpr pointer to member function, initialized with `&` of an
// overloaded name and given as a non-type template argument, names that
// function (llvm SandboxIR's GetIncomingBlockFn for GenericSetterWithIdx).
#include <cstdio>
struct B { int v; };
struct P {
  B b{7};
  B *get(unsigned) const { return const_cast<B *>(&b); }
  B *get(const int *) const { return nullptr; }
  void set(unsigned, B *) {}
};
template <auto G, auto S> struct Setter { static int run(const P &p) { return (p.*G)(0)->v; } };
int main() {
  P p;
  constexpr B *(P::*GF)(unsigned) const = &P::get;
  std::printf("%d\n", Setter<GF, &P::set>::run(p));
}
