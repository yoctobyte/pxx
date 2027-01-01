/* A variadic returning a struct BY VALUE on windowed xtensa: the hidden result
 * pointer takes argument word 0 and va_start steps over it. It was refused
 * until that was modelled; c_variadic_struct_results.c checks the values.
 * feature-a-variadic-c-functions-on-the-windowed-xtensa-abi */
#include <stdarg.h>

struct big { int a, b, c, d, e; };

static struct big pick(int n, ...) {
  struct big r = {0, 0, 0, 0, 0};
  va_list ap;
  va_start(ap, n);
  r.a = va_arg(ap, int);
  va_end(ap);
  return r;
}

int main(void) { return pick(1, 7).a - 7; }
