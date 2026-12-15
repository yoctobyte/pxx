// An array of class elements initialized from a braced list builds each
// element in its slot. A namespace-scope array was built in a local and
// copied by bytes, and a local array's braced elements were built in
// temporaries and assigned, so each std::string kept its short-string
// pointer into the dead copy (cmake's const cmDocumentationEntry
// cmDocumentationUsage[2] = {...}: free(): invalid size at exit). The
// elements a list leaves out are default-constructed, not left as zero bytes.
#include <stdio.h>
#include <string>
#include <vector>
#include <initializer_list>
struct E { std::string Name; std::string Brief; char P; };
const E usage[2] = { { "a1", "b1 a brief long enough to be on the heap" }, { "a2", "b2" } };
E three[3] = { { "x", "y", 'q' } };
struct T { int n; const char *s; };
const T plain[2] = { { 1, "one" }, { 2, "two" } };
static size_t total (std::initializer_list<E> l) { size_t n = 0; for (const E &e : l) n += e.Name.size () + e.Brief.size (); return n; }
int main () { setvbuf (stdout, 0, _IONBF, 0);
  printf ("%s %s %s %s %d\n", usage[0].Name.c_str (), usage[0].Brief.c_str (), usage[1].Name.c_str (), usage[1].Brief.c_str (), usage[1].P);
  printf ("%s %s %c [%s] %zu\n", three[0].Name.c_str (), three[0].Brief.c_str (), three[0].P, three[2].Name.c_str (), three[1].Brief.size ());
  printf ("%d %s %d %s\n", plain[0].n, plain[0].s, plain[1].n, plain[1].s);
  E local[3] = { { "l1", "local one long enough for the heap too" }, { "l2", "l2b" } };
  printf ("%s %s %s\n", local[0].Name.c_str (), local[0].Brief.c_str (), local[1].Brief.c_str ()); printf ("[%s] %zu\n", local[2].Name.c_str (), local[2].Brief.size ());
  printf ("%zu\n", total ({ { "ab", "cd" }, { "efg", "a longer brief that does not fit in place" } }));
  size_t n = 0;
  for (const E &e : { E { "k", "kk" }, E { "kept", "a kept list's long brief, on the heap" } }) n += e.Brief.size ();
  auto kept = { E { "v1", "v" }, E { "v2", "vv" } };
  for (const E &e : kept) n += e.Name.size ();
  static const std::initializer_list<E> st = { { "s1", "static" }, { "s2", "static two" } };
  for (const E &e : st) n += e.Brief.size ();
  printf ("%zu\n", n);
  return 0;
}
