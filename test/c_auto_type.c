/* GNU __auto_type: the type of the initializer, qualifiers before it
   included -- Linux's string_64.h writes `const __auto_type s0 = s;` in
   memset16/32/64. Compared with gcc. goal-compile-linux-tinyconfig */
#include <stdio.h>
struct pt { int x, y; };
static struct pt g = { 3, 4 };
__auto_type file_scope = 1234567890123LL;
static unsigned short us(void) { return 65535; }
int main(void)
{
    struct pt *p = &g;
    const __auto_type q = p;
    __auto_type c = (unsigned char)200;
    __auto_type d = 2.5 * 2;
    volatile __auto_type u = us();
    __auto_type sum = q->x + q->y;
    __auto_type a = 1;
    __auto_type b = a + 1;
    c += 100;
    printf("%d %d %d %g %d %lld %d %d\n", q->y, sum, c, d, u, file_scope, a, b);
    printf("%d %d %d %d %d\n", (int)sizeof(q), (int)sizeof(c), (int)sizeof(d), (int)sizeof(u), (int)sizeof(file_scope));
    return 0;
}
