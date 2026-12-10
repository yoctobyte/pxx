// equal to g++: a namespace-scope aggregate whose members are built by
// constructor calls is initialized dynamically (gcc ipa-modref.cc's
// `const modref_access_node unspecified_modref_access_node = {0, -1, -1,
// 0, -1, false, 0}` with poly_int members: the lowered C named function
// temporaries at file scope); constant tables stay static
#include <stdio.h>
struct P { long c; P () = default; template <typename T> constexpr P (const T &x) : c (x) { } };
struct node { P offset; P size; int idx; bool known; };
const node un = { 0, -1, -1, false };
static node un2 = { 5, 6, 7, true };
struct E { const char *n; int v; };
static const E tab[] = { { "a", 1 }, { "b", sizeof (int) }, { 0, -2 } };
int arr[3] = { 1, 2, 3 };
int main ()
{
  printf ("%ld %ld %d %d %ld\n", un.offset.c, un.size.c, un.idx, un.known, un2.size.c);
  printf ("%s %d %d %d\n", tab[1].n, tab[1].v, tab[2].v, arr[2]);
  return 0;
}
