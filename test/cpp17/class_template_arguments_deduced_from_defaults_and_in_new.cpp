#include <cstdio>
#include <algorithm>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>
template <class T = int> struct A { int s() const { return sizeof(T); } };
template <class T = void> struct S { int s() const { return 1; } }; template <> struct S<void> { int s() const { return 2; } };
template <class T = char, int N = 3> struct P { T a[N]; P() { a[0] = 'q'; } P(T x) { a[0] = x; } };
template <class T, class U = long> struct Two { T t; U u; Two(T x) : t(x), u(sizeof(U)) {} };
template <class... T> struct Pk { static constexpr int n = sizeof...(T); };
template <class T = double> struct L { L() {} L(std::initializer_list<T>) {} int s() const { return sizeof(T); } };
template <class T> int gen() { A x; return x.s() + (int)sizeof(T); }
static A glob; static const S cg{}; A unused;
int main() {
  A x; A y{}; const A z; std::printf("%d%d%d%d%d%d\n", x.s(), y.s(), z.s(), A{}.s(), A().s(), glob.s()); S s; std::printf("%d%d%d%d\n", s.s(), S{}.s(), S().s(), cg.s());
  P p; P q('z'); std::printf("%c%c%zu%zu\n", p.a[0], q.a[0], sizeof p, sizeof q); Two t(1); std::printf("%d %ld\n", t.t, t.u); Pk k; std::printf("%d%d\n", k.n, Pk{}.n); L l; L m{}; L i{1, 2}; std::printf("%d%d%d\n", l.s(), m.s(), i.s()); std::printf("%d\n", gen<char>());
  auto n1 = new A; auto n2 = new std::pair(1, 2.5); auto n3 = new P{'w'}; auto n4 = new A(); auto n5 = new std::vector{1, 2, 3}; std::printf("%d%g%c%d%zu\n", n1->s(), n2->second, n3->a[0], n4->s(), n5->size()); static A sq; std::printf("%d\n", sq.s());
  int a[]{3, 1, 2}; std::sort(a, a + 3, std::greater{}); std::printf("%d%d%d ", a[0], a[1], a[2]); std::sort(a, a + 3, std::less()); std::printf("%d%d%d\n", a[0], a[1], a[2]); std::greater g; std::plus add; std::printf("%d%d\n", g(2, 1), add(2, 3)); std::vector<std::string> v{"b", "a"}; std::sort(v.begin(), v.end(), std::less{}); std::printf("%s\n", v[0].c_str()); std::mutex mx; { std::lock_guard lk(mx); std::puts("locked"); } std::printf("%d\n", (int)std::invoke(std::multiplies{}, 6, 7));
}
