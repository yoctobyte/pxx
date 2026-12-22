#include <cstdio>
#include <cstring>
// __builtin_FILE/LINE/FUNCTION in a default argument: the caller's location
struct Loc { const char *f; int l; const char *fn; Loc (const char *f = __builtin_FILE (), int l = __builtin_LINE (), const char *fn = __builtin_FUNCTION ()) : f (f), l (l), fn (fn) {} };
static const char *base (const char *p) { const char *q = strrchr (p, '/'); return q ? q + 1 : p; }
static void show (int id, const char *file = __builtin_FILE (), int line = __builtin_LINE (), const char *func = __builtin_FUNCTION ()) { printf ("%d %s %d %s\n", id, base (file), line, func); }
template <class T> void tf (T t) { show (t); }
struct M { void mem () { show (3); Loc l; printf ("%s %d %s\n", base (l.f), l.l, l.fn); } };
static void one () { show (1); }
int main () {
  one (); show (2);
  M ().mem ();
  show (6,
        __FILE__);
  auto lam = [] { show (7); }; lam ();
  printf ("%s %d %s\n", base (__builtin_FILE ()), __builtin_LINE (), __builtin_FUNCTION ());
  Loc a, *b = new Loc ();
  printf ("%d %d %s\n", a.l, b->l, b->fn);
  delete b;
}
