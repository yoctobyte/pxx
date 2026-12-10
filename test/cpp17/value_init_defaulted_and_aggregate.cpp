// Value-initialization of a class whose default constructor is not
// user-provided zeroes the object first, then runs the implicit
// constructor ([dcl.init]/8): `v<int> a{}` with `v () = default` (gcc
// vec::copy), `T x = T ()` (genautomata `vla_hwint_t x = vla_hwint_t ()`),
// and `mixed m{}` / `mixed ()` of an aggregate whose member has a
// constructor. pxx left junk (genautomata and genmatch crashed) or skipped
// the member's constructor. g++ prints "1 7 7 1".
#include <cstdio>
#include <cstring>
template <typename T> struct v { T *m_vec; v () = default; v copy () const { v n{ }; if (m_vec) n.m_vec = m_vec; return n; } };
struct counted { int n; counted () : n (7) {} };
struct mixed { int x; counted c; long y; };
__attribute__((noinline)) void dirty () { volatile char b[256]; memset ((void *) b, 0xab, sizeof b); }
__attribute__((noinline)) void *f1 () { v<int> a{}; return a.m_vec; }
__attribute__((noinline)) long f2 () { mixed m{}; return m.x + m.y + m.c.n; }
__attribute__((noinline)) long f3 () { mixed m = mixed (); return m.x + m.y + m.c.n; }
__attribute__((noinline)) void *f4 () { v<int> e{}; return e.copy ().m_vec; }
int main ()
{
  dirty (); void *a = f1 ();
  dirty (); long b = f2 ();
  dirty (); long c = f3 ();
  dirty (); void *d = f4 ();
  std::printf ("%d %ld %ld %d\n", a == nullptr, b, c, d == nullptr);
  return 0;
}
