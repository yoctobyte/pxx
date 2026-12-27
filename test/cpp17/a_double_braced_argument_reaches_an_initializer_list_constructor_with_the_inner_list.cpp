#include <cstdio>
#include <initializer_list>
// f ({{a, b}}) with f taking an ArrayRef-like class: no element of an
// initializer_list<Addr> is made from {a, b}, so the constructors take
// {a, b} as one argument, the initializer_list constructor among them
// (llvm EPCGenericMemoryAccessTest: MemAccess->readUInt8s ({{A, B}}))
struct Addr { unsigned long v; static Addr from(unsigned long x) { return Addr{x}; } };
struct Ref {
  const Addr *p = nullptr; unsigned long n = 0;
  Ref(const Addr &one) : p(&one), n(1) {}
  Ref(std::initializer_list<Addr> l) : p(l.begin()), n(l.size()) {}
};
unsigned long sum(Ref r) { unsigned long s = 0; for (unsigned long i = 0; i < r.n; i++) s += r.p[i].v; return s * 10 + r.n; }
int main() {
  std::printf("%lu %lu\n", sum({{Addr::from(3), Addr::from(4)}}), sum({Addr::from(5)}));
}
