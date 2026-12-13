// a function the program declares with a name like gcc's atomic builtins
// is an ordinary call: libstdc++'s __gnu_cxx::__atomic_add_single
// (ext/atomicity.h) was taken for a builtin, never emitted, and the C stage
// said "call to undeclared function" (cmake cmGeneratedFileStream.cxx).
// The real builtins (__atomic_fetch_add) still are builtins.
#include <ext/atomicity.h>
#include <cstdio>
namespace mine { inline int __sync_twice(int x) { return 2 * x; } }
using namespace mine;
int main() {
  _Atomic_word w = 5;
  __gnu_cxx::__atomic_add_dispatch(&w, 3);
  int r = __gnu_cxx::__exchange_and_add_dispatch(&w, 1);
  int v = 10;
  int old = __atomic_fetch_add(&v, 4, __ATOMIC_SEQ_CST);
  std::printf("%d %d %d %d %d\n", (int)w, r, old, v, __sync_twice(21));
  return 0;
}
