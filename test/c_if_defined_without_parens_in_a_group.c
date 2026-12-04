/* `defined X` without parentheses took the `)` after it, which closes the
   enclosing group: `(1 || defined X) && 0` read as `(1 || defined X && 0)`
   and was true. gnulib's fcntl.h then included <io.h> on Linux. gcc is the
   oracle. */
#include <stdio.h>
#define D 1
int main(void) {
#if (0 || 1 || defined NOPE) \
    && (defined _WIN32 && ! defined __CYGWIN__)
  puts("a wrong");
#else
  puts("a right");
#endif
#if (1 || defined NOPE) && 0
  puts("b wrong");
#else
  puts("b right");
#endif
#if (defined D) && (defined NOPE)
  puts("c wrong");
#else
  puts("c right");
#endif
#if ((defined D) || defined NOPE) && !(defined NOPE)
  puts("d right");
#else
  puts("d wrong");
#endif
#if defined(D) && (defined D)
  puts("e right");
#endif
  return 0;
}
