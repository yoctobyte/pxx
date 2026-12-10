// A string literal bound to a reference to its array (const char (&)[N]),
// directly or forwarded by make_unique: the C stage did not lower &"text"
// (IR_UNSUPPORTED kind 2, gcc analyzer/sm-signal.cc and sm-malloc.cc).
#include <stdio.h>
#include <string.h>
#include <memory>
struct Ev { const char *m; int n; Ev (const char *s, int k) : m (s), n (k) {} };
template <unsigned N> static unsigned len (const char (&a)[N]) { return N + (unsigned) strlen (a); }
static const char *pick (const char (&a)[4]) { return a + 1; }
int main () {
  std::unique_ptr<Ev> e = std::make_unique<Ev> ("later on,"
    " when delivered", 3);
  printf ("%s %d %u %s\n", e->m, e->n, len ("ab" "cde"), pick ("xyz"));
  return 0;
}
