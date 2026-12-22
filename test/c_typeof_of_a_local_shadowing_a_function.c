/* typeof(x) where the local x shadows a libc function (index) or a declared one:
   the local's type, not a function type. bug-c-typeof-of-a-local-shadowing-a-function */
#include <stdio.h>
#include <stdint.h>
#include <strings.h>
int foo(void);
#define FMT(x) _Generic((x), int: "int", unsigned: "unsigned", default: "other")
int main(void)
{
    uint32_t index = 2, other = 3;
    unsigned foo = 4;
    typeof(index) a = index;
    __typeof__(other) b = other;
    typeof(foo) c = foo;
    printf("%s %s %s %d %d %d\n", FMT(a), FMT(index), FMT(b), (int)sizeof(typeof(index)), (int)sizeof(c), (int)c);
    return 0;
}
int foo(void) { return 1; }
