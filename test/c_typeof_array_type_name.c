/* typeof of an abstract array type-name, `__typeof__(u64 [8])` -- Linux's
   DECLARE_PER_CPU(u64 [X86_PMC_IDX_MAX], pmc_prev_left) -- is that array
   type, as sizeof(u64 [8]) already was. Compared with gcc.
   goal-compile-linux-tinyconfig */
#include <stdio.h>
typedef unsigned long long u64;
typedef short S3[3];
__typeof__(u64 [8]) arr;
__typeof__(int [2][5]) m;
__typeof__(S3 [4]) s34;
extern __typeof__(u64 [8]) ext_arr;
__typeof__(u64 [8]) ext_arr;
int main(void)
{
    int i;
    for (i = 0; i < 8; i++) arr[i] = (u64)i * 3;
    m[1][4] = 7;
    s34[3][2] = 9;
    printf("%d %d %d %d %d\n", (int)sizeof(arr), (int)sizeof(m), (int)sizeof(m[0]),
           (int)sizeof(s34), (int)sizeof(s34[0]));
    printf("%llu %d %d %d\n", arr[7], m[1][4], s34[3][2], (int)sizeof(ext_arr));
    return 0;
}
