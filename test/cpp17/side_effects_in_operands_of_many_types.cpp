// operands with side effects: classes, bit-fields, member pointers, virtual calls, assignments
#include <algorithm>
#include <cstdio>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>
using std::string; using std::vector;
static int live = 0, n = 0; static int nx() { return ++n; }
struct R { string s; R(const char *p) : s(p) { ++live; } R(const R &o) : s(o.s) { ++live; } R(R &&o) noexcept : s(std::move(o.s)) { ++live; o.s = "moved"; } ~R() { --live; } R &operator=(const R &) = default;
  R &operator<<(R o) { s += o.s; return *this; } R plus(const R &o) const { R r(*this); r.s += o.s; return r; } R &&rv() && { return std::move(*this); } const string &str() const & { return s; } };
static R mk(int i) { return R(std::to_string(i).c_str()); }
struct Bf { unsigned long long a : 40; int b : 5; unsigned c : 3; bool f : 1; }; enum class E : unsigned char { A, B, C }; static E en(int i) { return (E)i; }
struct M { int v; M(int x) : v(x) {} int get(int x) const { return v * 100 + x; } virtual int vg(int x) { return v * 1000 + x; } virtual ~M() {} }; struct M2 : virtual M { M2() : M{7} {} int vg(int x) override { return -x; } };
static M ms[4] = {{1}, {2}, {3}, {4}}; typedef int (*Fp)(int, int); static int add(int a, int b) { return a * 10 + b; } static int sub(int a, int b) { return a * 10 - b; } static Fp fps[2] = {add, sub}; static Fp pick(int i) { std::printf("p%d ", i); return fps[i]; }
struct Args { string a; std::unique_ptr<int> p; double d; Args(string x, std::unique_ptr<int> q, double e) : a(std::move(x)), p(std::move(q)), d(e) {} };
struct RA { const string &r; int &i; char c; RA(const string &x, int &y, char z) : r(x), i(y), c(z) {} };
static string gs = string("g").append(std::to_string(nx())).append(std::to_string(nx())); static int garr[3] = {nx(), nx(), nx()}; static vector<int> gv{nx(), nx()};
template <class... T> string cat(T &&...t) { std::ostringstream o; (o << ... << t); return o.str(); } template <class T> T &chain(T &t) { ++n; return t; }
static int early(bool b) { n = 0; string s = b ? string("y").append(std::to_string(nx())).append(std::to_string(nx())) : string("n"); return b && (string("a") + std::to_string(nx())).size() > 1 ? (int)s.size() : -1; }
int main() {
  std::printf("%s %d%d%d %d%d\n", gs.c_str(), garr[0], garr[1], garr[2], gv[0], gv[1]);
  { n = 0; R r("x"); r << mk(nx()) << mk(nx()) << r.plus(mk(nx())); std::printf("%s %d\n", r.s.c_str(), live); std::printf("%s\n", mk(nx()).plus(mk(nx())).plus(mk(nx())).str().c_str()); } std::printf("live %d\n", live);
  { Bf b{}; n = 0; Bf *q = &b; q->a = nx() * 1000000007LL; q->b = -nx(); (q + 0)->c = nx(); q->f = nx(); q->a += nx(); q->b += nx(); q->c <<= 1; std::printf("%llu %d %u %d\n", (unsigned long long)q->a, b.b, b.c, b.f); }
  { E es[3]; int i = 0; es[i++] = en(2); es[i++] = en(1); es[i] = en(0); std::printf("%d%d%d\n", (int)es[0], (int)es[1], (int)es[2]); double ds[2]; float f = 1; int k = 0; ds[k++] = nx() / 2.0; ds[k] = f += nx(); f *= nx(); std::printf("%g %g %g\n", ds[0], ds[1], f); long double ld = 1; ld += nx(); ld *= nx(); std::printf("%Lg\n", ld); unsigned char u = 250; u += nx(); u -= nx() * 2; std::printf("%d\n", u); char *cp = new char[8]; char *w = cp; *w++ = 'a' + (nx() & 1); *w++ = 'b'; *w = 0; w -= std::min(nx(), 2); std::puts(w); delete[] cp; }
  { n = 0; M *m = ms; std::printf("%d\n", (m++)->get(nx())); std::printf("%d\n", (m++)->vg(nx())); n = 0; std::printf("%d\n", ms[nx()].get(nx())); std::printf("%d\n", ms[nx() - 2].vg(nx())); int (M::*pm)(int) const = &M::get; n = 0; std::printf("%d\n", (ms[nx()].*pm)(nx())); M2 m2; std::printf("%d\n", chain(m2).get(nx())); std::printf("%d\n", chain(m2).vg(nx())); int M::*pd = &M::v; ms[nx() - 5].*pd = nx(); std::printf("%d%d%d%d\n", ms[0].v, ms[1].v, ms[2].v, ms[3].v); }
  { n = 0; std::printf("%d\n", pick(nx())(nx(), 5)); std::printf("%d\n", (*pick(0))(nx(), 5)); std::function<int(int)> fn = [](int x) { return x + n; }; std::printf("%d\n", fn(nx())); auto l = [k = nx()](int x) mutable { k += nx(); return k * x; }; std::printf("%d\n", l(nx())); }
  { n = 0; Args a{std::to_string(nx()), std::make_unique<int>(nx()), nx() / 2.0}; std::printf("%s %d %g\n", a.a.c_str(), *a.p, a.d); int i = 5; string s = "ref"; RA ra{chain(s), chain(i), (char)('a' + nx())}; s += "!"; ++i; std::printf("%s %d %c\n", ra.r.c_str(), ra.i, ra.c); std::tuple<int, string, double> t{nx(), std::to_string(nx()), nx()}; std::printf("%d %s %g\n", std::get<0>(t), std::get<1>(t).c_str(), std::get<2>(t)); std::pair<string, int> pr{cat(nx(), "-"), nx()}; std::printf("%s %d\n", pr.first.c_str(), pr.second); }
  std::printf("%d %d\n", early(true), early(false)); std::map<string, vector<int>> mp; n = 0; mp[std::to_string(nx())].push_back(nx()); mp[cat("k", nx())] = {nx(), nx()}; mp["1"].insert(mp["1"].end(), {nx(), nx()});
  struct P { int a, b; } ps[4] = {}; struct Q { static P mk(int x) { return P{x, x + 1}; } }; n = 0; ps[nx() - 1] = Q::mk(nx()); ps[nx()] = ps[nx() - 4]; for (P &p : ps) std::printf("%d%d ", p.a, p.b); std::puts("");
  struct VA { int v = 0; virtual VA &operator=(int x) { v = x; return *this; } VA &operator+=(const std::string &s) { v += (int)s.size(); return *this; } virtual ~VA() {} } va[4]; n = 0; va[nx()] = nx(); va[nx() - 1] += cat(nx(), nx()); std::printf("%d%d%d%d\n", va[0].v, va[1].v, va[2].v, va[3].v); string ss[4]; n = 0; ss[nx()] = std::to_string(nx()); ss[nx() - 1] += "x" + std::to_string(nx()); std::printf("%s|%s|%s|%s\n", ss[0].c_str(), ss[1].c_str(), ss[2].c_str(), ss[3].c_str()); for (auto &e : mp) { std::printf("%s:", e.first.c_str()); for (int v : e.second) std::printf(" %d", v); std::puts(""); }
  n = 0; std::cout << (nx() ? "t" : "f") << std::hex << (nx() << nx()) << std::dec << ' ' << std::optional<int>(nx()).value_or(nx()) << ' ' << static_cast<unsigned>(nx() << 3 | nx()) << '\n'; std::istringstream is("3 4 5"); int a[3] = {0}, i = 0; is >> a[i++] >> a[i++] >> a[i++]; std::cout << a[0] << a[1] << a[2] << std::endl;
  for (int k = 0; k < 3; k++) { n = k; string s; s.append(1, (char)('a' + nx())).append((size_t)nx(), 'z').insert(0, std::to_string(nx())); std::cout << s << (k == 2 ? "\n" : ","); } int sum = 0; vector<int> v{3, 1, 2}; std::sort(v.begin(), v.end()); for (auto it = v.begin(); it != v.end();) sum = sum * 10 + *it++; std::cout << sum << ' ' << live << '\n';
}
