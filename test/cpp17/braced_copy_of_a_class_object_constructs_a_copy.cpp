// T{obj} of a class without user constructors, from an lvalue or a const
// object of the class (or a derived one), constructs a copy; as the object
// of a member call it is a temporary (cmake cmCoreTryCompile's
// cmArgumentParser<Arguments>{ Base }.Bind (...)).
#include <cstdio>
#include <vector>
struct S { std::vector<int> v; S &&add(int k) && { v.push_back(k); return static_cast<S &&>(*this); } int sum() const { int s = 0; for (int x : v) s += x; return s; } };
struct P { int a; P &&add(int k) && { a += k; return static_cast<P &&>(*this); } };
struct B0 { std::vector<int> v; };
struct D : private B0 { D &&add(int k) && { v.push_back(k); return static_cast<D &&>(*this); } int n() const { return (int)v.size(); } };
const S s0{{1, 2}};
const P p0{5};
const D d0{};
int main() {
  S s1 = S{s0}.add(3);
  P p1 = P{p0}.add(1);
  D d1 = D{d0}.add(1);
  int k = S{s0}.sum();
  std::printf("%d %d %d %d\n", s1.sum(), p1.a, d1.n(), k);
}
