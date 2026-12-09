// Base::operator=(x) where Base declares none names its implicit
// assignment (std::list's _List_size::operator=); and a parameter's
// top-level const is not mangled, so std::list links against
// libstdc++.so's _List_node_base::_M_hook(_List_node_base* const).
#include <stdio.h>
#include <list>

struct S { int n = 1; int m = 2; };
struct D : S {
  int own = 5;
  void reset() { S::operator=(S()); }
  void copy_from(const S &o) { S::operator=(o); }
};

int main() {
  D d;
  d.n = 7; d.m = 8;
  d.reset();
  int a = d.n + d.m;
  S src; src.n = 40; src.m = 2;
  d.copy_from(src);
  std::list<int> l;
  for (int i = 1; i <= 4; i++) l.push_back(i * 10);
  l.push_front(5);
  l.pop_back();
  int s = 0;
  for (int x : l) s += x;
  printf("%d %d %d %zu %d\n", a, d.n + d.m, d.own, l.size(), s);
  return 0;
}
