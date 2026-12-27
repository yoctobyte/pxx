#include <cstdio>
#include <cstring>
#include <functional>
#include <typeinfo>
// typeid of a pointer to member, and std::function holding one
// (llvm-readtapi: std::function<Expected (const InterfaceFile &, Arch)>
// = &InterfaceFile::extract)
struct F { int k; int get(int a) const { return k + a; } };
int main() {
  std::function<int(const F &, int)> f = &F::get;
  F x{40};
  const std::type_info &t = typeid(&F::get), &d = typeid(&F::k);
  std::printf("%d %s %s %d\n", f(x, 2), t.name(), d.name(), (int)(f.target_type() == t));
}
