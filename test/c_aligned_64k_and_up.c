/* aligned(N) for N of 65536 and more: N shares its word with other
   attributes, and these used to be dropped. */
#include <stdio.h>
static int a64k __attribute__((aligned(65536)));
static char b64k[100] __attribute__((aligned(65536)));
static int d64k __attribute__((aligned(65536))) = 3;
int a128k __attribute__((aligned(131072)));
_Alignas(65536) int al;
struct __attribute__((aligned(65536))) big { int a; } s, sd = { 1 };
struct holds { char c; int m __attribute__((aligned(65536))); };
typedef int t64k __attribute__((aligned(65536)));
t64k viatypedef;
int a32k __attribute__((aligned(32768)));
#define LOW(x, n) (int)((unsigned long)&(x) & ((n) - 1))
int main(void)
{
    printf("%d %d %d %d %d\n", LOW(a64k, 65536), LOW(b64k, 65536), LOW(d64k, 65536), LOW(a128k, 131072), LOW(al, 65536));
    printf("%d %d %d %d\n", LOW(s, 65536), LOW(sd, 65536), LOW(viatypedef, 65536), LOW(a32k, 32768));
    printf("%lu %lu %lu %d\n", (unsigned long)sizeof(struct big), (unsigned long)sizeof(struct holds),
           (unsigned long)_Alignof(struct holds), d64k + sd.a);
    return 0;
}
