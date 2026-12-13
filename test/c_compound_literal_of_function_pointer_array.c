/* A compound literal whose type is an array of function pointers spelled
   out, `(int (*[2]) (int)) {&a, &b}` (pxx's C++ emitter writes it for a
   pack-expanded member array, fmt's parse_funcs_ {&invoke_parse<T,
   Char>...}), and the unsized `(int (*[]) (int)) {..}`. The abstract
   declarator's bound was dropped and the literal parsed as one pointer:
   "expected '}'". Exits 42 when every call lands. */
#include <string.h>
static int a (int x) { return x + 1; }
static int b (int x) { return x + 2; }
typedef int (*pf) (int);
int main (void) {
  pf fs[2];
  memcpy (fs, ((int (*[2]) (int)) {&a, &b}), sizeof fs);
  int (**r) (int) = (int (*[]) (int)) {b, a, b};
  pf *q = (pf[2]) {a, b};
  /* 2 + 3 + 2 + 2 + 3 + 30 */
  return fs[0] (1) + fs[1] (1) + r[0] (0) + r[1] (1) + q[1] (1) + r[2] (28);
}
