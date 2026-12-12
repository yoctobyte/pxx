// Built with `-include cstdint` (ninja's googletest): uintptr_t comes from
// the forced header. The C++ runtime is preprocessed as C of its own and
// took the -include too, so cstdint's `namespace std` stopped the C parser.
#include <stdio.h>
int main () {
  int x = 5;
  uintptr_t p = reinterpret_cast<uintptr_t> (&x);
  try { if (p % alignof (int) == 0) throw 3; } catch (int e) { printf ("caught %d\n", e); }
  return 0;
}
