// one address per constexpr object, objects made and returned by calls, declared conditions
#include <cstdio>
#include <memory>
template <long N> struct I { static constexpr long v = N; };
#define P(e) printf ("%ld\n", I<(e)>::v)
struct A { int x; constexpr const A *self () const { return this; } constexpr const int &r () const { return x; } constexpr explicit operator bool () const { return x > 2; } constexpr A next () const { return A { x - 1 }; } };
constexpr A a { 5 }, b { 5 };
constexpr const A *pick (bool k) { return k ? &a : &b; }
constexpr int two () { const A *p = pick (true), *q = pick (false); int s = p->x * 10 + q->x; return p == q ? -1 : s; }
constexpr int cnt () { int n = 0; A c = a; while (A d = c) { c = d.next (); ++n; } return n * 10 + c.x; }
constexpr int fr () { int n = 0; for (A c = a; A d = c.next (); c = d) n = n * 10 + d.x; return n; }
constexpr int pc (const char *s) { int n = 0; while (char c = *s++) n += c == 'a'; if (int k = n) return k; else return k - 1; }
constexpr int mut () { A t { 1 }; A *p = std::addressof (t); p->x += 4; const int &r = t.r (); p->x++; return r * 10 + t.x; }
int main ()
{
  P (&a == &a); P (&a == &b); P (a.self () == &a); P (a.self () == b.self ()); P (std::addressof (a) == a.self ()); P (pick (true) == &a); P (pick (false) == pick (false)); P (pick (true) == pick (false));
  P (two ()); P (cnt ()); P (fr ()); P (pc ("banana")); P (pc ("xyz")); P (mut ()); P (a.next ().next ().x); P (a.next ().r ()); P (&a.r () == &a.x);
  return 0;
}
