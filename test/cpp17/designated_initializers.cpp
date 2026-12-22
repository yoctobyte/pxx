// designated initializers: struct, union, nested, anonymous members, defaults
// of the members left out
#include <cstdio>
#include <string>
typedef const char *(*fnp) (int);
static const char *f1 (int) { return "f1"; }
static const char *const multi[] = { "m0", "m1" };
struct D { const char *name; union { const char *single; const char *const *multi; fnp function; } output; int n; };
static const D data[] = {
  { "a", { .single = "s" }, 1 },
  { "b", { .multi = multi }, 2 },
  { "c", { .function = f1 }, 3 },
  { "d", { 0 }, 4 },
};
struct P { int x = 7; int y; const char *s = "dflt"; int z[3]; };
union U { int i; double d; char c[8]; };
static U gu = { .d = 2.5 };
static P gp = { .y = 3, .z = {1, 2} };
struct Q { P p; int k; };
static int sum (P p) { return p.x + p.y + p.z[1]; }
int main () {
  printf ("%s %s %s %d\n", data[0].output.single, data[1].output.multi[1], data[2].output.function (1), data[3].n);
  P a = { .x = 1, .y = 2 }; P b { .s = "q" }; Q q = { .p = { .y = 5 }, .k = 9 };
  printf ("%d %d %s %d | %d %d %s\n", a.x, a.y, a.s, a.z[0], b.x, b.y, b.s);
  printf ("%g %d %d %d %d\n", gu.d, gp.x, gp.y, gp.z[1], gp.z[2]);
  printf ("%d %d %d %s\n", q.p.x, q.p.y, q.k, q.p.s);
  printf ("%d %d\n", sum ({ .y = 4 }), sum (P { .x = 1, .z = { 0, 6 } }));
  U u = { .c = "abc" }; printf ("%s\n", u.c);
}
struct An { int a; union { int i; float f; }; struct { int p, q; }; int e = 8; };
static An an = { .a = 1, .f = 1.5f, .p = 3, .q = 4 };
template <class T> T mkt (int v) { return T { .y = v }; }
constexpr P cp = { .x = 3, .z = { 4 } }; static_assert (cp.x + cp.z[0] == 7, "");
struct Str { std::string s; int n; std::string t = "tt"; };
static struct Run { Run () { An b = { .i = 5 }; printf ("%d %g %d %d %d | %d %d %d\n", an.a, an.f, an.p, an.q, an.e, b.a, b.i, b.e);
  P m = mkt<P> (6); Str s = { .n = 3 }; Str s2 = { .s = "long enough to be on the heap", .t = "u" };
  printf ("%d %d %s[%s] %d %s %s\n", m.x, m.y, s.t.c_str (), s.s.c_str (), s2.n, s2.s.c_str (), s2.t.c_str ()); } } run;
