#include <cstdio>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <sstream>
#include <algorithm>
#include <functional>
#include <string_view>
#include <array>
#include <deque>
#include <list>
struct G { int id; explicit G(int i) : id(i) {} G(const G &o) : id(o.id + 100) {} ~G() { std::printf("g%d ", id); } explicit operator bool() const { return id > 1; } };
int w1() { int n = 4, r = 0; while (G g{n}) { n--; if (n == 2) continue; r += n; } return r; }
int w2() { int n = 4; while (G g{n}) { n--; for (int i = 0; i < 2; i++) { G h(50 + i); if (i) break; } if (n == 1) return n; } return -1; }
int w3() { try { int n = 2; while (G g{n}) n--; throw 5; } catch (int e) { return e; } }
int w4() { int n = 3, r = 0; for (; G g{n}; n--) { switch (n) { case 3: continue; default: r += 10; break; } r++; } return r; }
int w5() { int n = 0; do { G g(n); if (n == 1) continue; } while (++n < 3); return n; }
int w6(int k) { switch (G g(k); g.id) { case 1: return 1; case 2: { G h(9); [[fallthrough]]; } case 3: return 3; } return 0; }
struct B { virtual ~B() { std::printf("~B "); } virtual int v(int x = 1) const { return x; } virtual B *clone() const { return new B(*this); } };
struct D1 : B { int a[3] = { 1, 2, 3 }; ~D1() override { std::printf("~D1 "); } int v(int x = 2) const override { return a[1] * 100 + x; } D1 *clone() const override { return new D1(*this); } };
struct P2 { long pad; virtual int w() { return 7; } virtual ~P2() {} };
struct M : P2, D1 { int w() override { return 8; } int v(int x) const override { return D1::v(x) + 1; } M *clone() const override { return new M(*this); } };
template <int I> int fact() { if constexpr (I <= 1) return 1; else return I * fact<I - 1>(); }
struct Cmp { bool operator()(const std::string &a, const std::string &b) const { return a.size() != b.size() ? a.size() < b.size() : a < b; } };
static int cnt = 0; int tick() { return ++cnt; }
struct Mat { double d[2][2]; Mat operator*(const Mat &o) const { Mat r{}; for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) for (int k = 0; k < 2; k++) r.d[i][j] += d[i][k] * o.d[k][j]; return r; } };
int main() {
  std::printf("%d\n", w1()); std::printf("%d\n", w2()); std::printf("%d\n", w3()); std::printf("%d\n", w4()); std::printf("%d\n", w5()); std::printf("%d\n", w6(2));
  { B *b = new M; P2 *p = dynamic_cast<P2 *>(b); std::printf("%d %d %d ", b->v(), p->w(), dynamic_cast<M *>(p) == b); B *c = b->clone(); std::printf("%d ", c->v(5)); delete c; delete p; std::puts(""); }
  std::printf("%d\n", fact<6>());
  std::map<std::string, std::vector<int>, Cmp> m; m["bbb"].push_back(1); m["a"].push_back(2); m["cc"]; m["bbb"].push_back(3); for (auto &[k, v] : m) std::printf("%s:%zu ", k.c_str(), v.size()); std::puts("");
  int arr[4] = { 0, 1, 2, 3 }; int i = 0; arr[i++] += 5; arr[tick()] *= 10; arr[3] <<= tick(); std::printf("%d %d %d %d %d\n", arr[0], arr[1], arr[2], arr[3], i);
  Mat a{ { { 1, 2 }, { 3, 4 } } }; auto z = a * a * a; std::printf("%g %g %g %g\n", z.d[0][0], z.d[0][1], z.d[1][0], z.d[1][1]);
  std::ostringstream os; os << std::hex << 255 << ' ' << std::dec << 3.25 << ' ' << true << ' ' << std::boolalpha << false; std::puts(os.str().c_str());
  std::istringstream is("12 abc 3.5"); int n; std::string s; double d; is >> n >> s >> d; std::printf("%d %s %g %d\n", n, s.c_str(), d, (int)is.eof());
  std::function<int(int)> fib = [&](int q) { return q < 2 ? q : fib(q - 1) + fib(q - 2); }; std::printf("%d\n", fib(15));
  std::string_view sv = "hello world"; std::printf("%zu %.*s\n", sv.find("wor"), 5, sv.substr(6).data());
  std::deque<int> dq; for (int j = 0; j < 700; j++) { dq.push_front(j); if (j % 3 == 0) dq.pop_back(); } std::printf("%zu %d %d\n", dq.size(), dq.front(), dq.back());
  std::list<int> li{ 3, 1, 2 }; li.sort(); li.splice(li.begin(), li, std::prev(li.end())); for (int q : li) std::printf("%d ", q); std::puts("");
  std::array<std::array<short, 3>, 2> aa{ { { 1, 2, 3 }, { 4, 5, 6 } } }; int t = 0; for (auto &r : aa) for (auto e : r) t = t * 3 + e; std::printf("%d\n", t);
  unsigned char uc = 200; uc += 100; short sh = 32767; sh++; char ch = 'a'; ch += 1.9; std::printf("%d %d %c %d\n", uc, sh, ch, (uc << 28) >> 28);
  int M::*pm = nullptr; int (B::*pf)(int) const = &B::v; D1 dd; std::printf("%d %d\n", (dd.*pf)(3), pm == nullptr);
}
