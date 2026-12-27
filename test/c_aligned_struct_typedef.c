/* aligned(...) arguments Linux writes: a struct's size, a quotient, a sum
   in a shift, and an aligned typedef OF A STRUCT (call_single_data_t):
   the attribute after the typedef's name aligns the typedef. */
#include <stdio.h>
struct __call_single_data { void *a, *b, *c; unsigned flags; };
typedef struct __call_single_data call_single_data_t
    __attribute__((__aligned__(sizeof(struct __call_single_data))));
typedef struct __call_single_data csd32_t __attribute__((__aligned__(32)));
struct cache { char x; } __attribute__((__aligned__(64/8)));
struct ts { char x; } __attribute__((__aligned__((((1ul) << 12) << (2 + 0)))));
union u2 { long l; char c[32]; };
struct w { char x; } __attribute__((aligned(sizeof(union u2))));
struct h { char c; call_single_data_t d; };
struct h2 { char c; csd32_t d; };
int main(void)
{
    printf("%d %d %d %d\n", (int)_Alignof(call_single_data_t), (int)sizeof(struct h),
           (int)_Alignof(csd32_t), (int)sizeof(struct h2));
    printf("%d %d %d %d\n", (int)_Alignof(struct cache), (int)_Alignof(struct ts),
           (int)_Alignof(struct w), (int)sizeof(struct w));
    return 0;
}
