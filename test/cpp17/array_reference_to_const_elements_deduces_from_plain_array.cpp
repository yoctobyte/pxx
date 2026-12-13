// `template <typename T, size_t N> f (const T (&)[N])` deduces T and N from
// a plain (non-const) array: the reference binds to a more cv-qualified
// array. pxx deduced `const T` from `char` element against element and
// failed, so std::size (buf) of a char array had no viable function (llvm
// NativeFormatting.cpp's ::memset (NumberBuffer, '0', std::size
// (NumberBuffer)), Signals.inc's backtrace (StackTrace, std::size
// (StackTrace))).
#include <iterator>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
template <typename T, size_t N> size_t sz (const T (&)[N]) { return N; }
template <typename T> size_t three (const volatile T (&)[3]) { return 3; }
template <typename T, size_t N> size_t keep (T (&)[N]) { return N * 100; }
static void *stack_trace[256];
int main () {
  char buf[20];
  ::memset (buf, '0', std::size (buf));
  const int ci[4] = {1, 2, 3, 4};
  int b3[3] = {};
  printf ("%zu %zu %zu %zu %zu %zu %c\n", std::size (buf), std::size (stack_trace), sz (buf), sz (ci),
          three (b3), keep (b3), buf[19]);
}
