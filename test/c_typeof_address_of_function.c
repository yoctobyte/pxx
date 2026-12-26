/* typeof(&fn) is fn's pointer type, as typeof(fn) * is: Linux's initcalls
   assert __same_type(initcall_t, &fn) (__builtin_types_compatible_p), and
   typeof(&fn) read as a plain pointer with no call signature. Compared
   with gcc. goal-compile-linux-tinyconfig */
#include <stdio.h>
typedef int (*initcall_t)(void);
typedef long (*two_t)(long, int);
static int plain(void) { return 7; }
static long two(long a, int b) { return a * b; }
_Static_assert(__builtin_types_compatible_p(initcall_t, __typeof__(&plain)), "initcall");
_Static_assert(__builtin_types_compatible_p(two_t, __typeof__(&two)), "two");
int main(void)
{
    __typeof__(&plain) p = plain;
    __typeof__(&two) q = &two;
    printf("%d %ld %d\n", p(), q(6, 7),
           __builtin_types_compatible_p(__typeof__(&plain), __typeof__(plain) *));
    return 0;
}
