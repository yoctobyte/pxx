// A braced local array whose elements make class temporaries: each is
// constructed once and destroyed once at the end of the full-expression.
// The emitter ran the initializer twice (the second run only to find its
// brace), so a second set of temporaries got destructors that ran on
// objects never constructed: ninja's GraphTest.EdgeQueuePriority,
// `Edge *edges[3] = { GetNode("out1")->in_edge(), ... }`, free(): invalid size.
#include <string>
#include <stdio.h>
struct N { int v; int *in_edge () { return &v; } };
static N ns[3] = {{1}, {2}, {3}};
static int calls, made, gone;
struct C { int k; C (int k) : k (k) { made++; } C (const C &o) : k (o.k) { made++; } ~C () { gone++; } };
N *GetNode (const std::string &s) { calls++; return &ns[s[3] - '1']; }
int pick (const C &c) { return c.k; }
int main () {
  const int n = 3;
  int *(e)[n] = {
    GetNode ("out1")->in_edge (),
    GetNode ("out2")->in_edge (),
    GetNode ("out3")->in_edge (),
  };
  printf ("%d %d %d %d\n", *e[0], *e[1], *e[2], calls);
  std::string big = "a long string past the local buffer";
  int *f[2] = { GetNode (big.substr (0, 3) + "2")->in_edge (), GetNode (std::string ("out3"))->in_edge () };
  printf ("%d %d %d\n", *f[0], *f[1], calls);
  int g[3] = { pick (C (4)), pick (C (5)), pick (6) };
  printf ("%d %d %d | %d %d\n", g[0], g[1], g[2], made, gone);
}
