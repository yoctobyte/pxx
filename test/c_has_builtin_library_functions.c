/* __has_builtin of the library builtins */
#include <stdio.h>
#if __has_builtin(__builtin___clear_cache) && __has_builtin(__builtin_trap) && __has_builtin(__builtin_puts) && __has_builtin(__builtin_expect_with_probability)
int a = 1;
#else
int a = 0;
#endif
#if __has_builtin(__builtin_no_such)
int b = 1;
#else
int b = 0;
#endif
int main(void) { printf("%d %d\n", a, b); return 0; }
