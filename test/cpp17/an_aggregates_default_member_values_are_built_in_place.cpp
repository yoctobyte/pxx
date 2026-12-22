#include <cstdio>
#include <string>
#include <vector>
// an aggregate's omitted members with a class-typed default initializer are
// constructed in place (they were copied bitwise)
struct Str { std::string s; int n; std::string t = "tt"; };
struct In { std::string a = "in-a"; std::string b; };
struct Out { int k; In i = { "given" }; std::vector<int> v = { 1, 2, 3 }; In j; std::string u { 3, 'x' }; };
struct Cnt { static int live; int id; Cnt () : id (++live) {} Cnt (int k) : id (k) { ++live; } Cnt (const Cnt &o) : id (o.id + 100) { ++live; } ~Cnt () { --live; } };
int Cnt::live = 0;
struct WC { int a; Cnt c = Cnt (7); Cnt d { 8 }; Cnt e; };
static Str gs = { "global" };
static Str mk () { return { "ret", 4 }; }
int main () {
  Str s = { "abc", 3 }; Str *p = new Str { "heap", 5 }; Str arr[2] = { { "a0" }, { "a1", 1, "zz" } }; Str r = mk (), c = s;
  printf ("%s %d %s|%s %s|%s %s %s|%s %s|%s %s|%s\n", s.s.c_str (), s.n, s.t.c_str (), p->s.c_str (), p->t.c_str (), arr[0].t.c_str (), arr[1].s.c_str (), arr[1].t.c_str (), r.s.c_str (), r.t.c_str (), gs.s.c_str (), gs.t.c_str (), c.t.c_str ());
  delete p;
  Str *q = new Str[3] { { "x" }, { "y", 2 }, mk () }; printf ("%s %s %s %s\n", q[0].t.c_str (), q[1].s.c_str (), q[2].s.c_str (), q[2].t.c_str ()); delete[] q;
  Str *m = new Str (mk ()), *k = new Str { mk () }; printf ("%s %s\n", m->t.c_str (), k->s.c_str ()); delete m; delete k;
  Out o = { 9 };
  printf ("%d %s [%s] %zu %s %s %s\n", o.k, o.i.a.c_str (), o.i.b.c_str (), o.v.size (), o.j.a.c_str (), o.j.b.c_str (), o.u.c_str ());
  { WC w = { 1 }; printf ("%d %d %d %d\n", w.c.id, w.d.id, w.e.id, Cnt::live); }
  printf ("%d\n", Cnt::live);
}
