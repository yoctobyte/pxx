/* aligned(sizeof(T)) and __aligned__(__alignof__(T)) where T is a
   typedef of a scalar (Linux: kernel_ulong_t, u32 via __u32): the lexer
   evaluates attributes before the parser has types, and fell back to 16
   where gcc lays out 8 and 4. Compared with gcc.
   goal-compile-linux-tinyconfig */
#include <stdio.h>
typedef unsigned long kernel_ulong_t;
typedef unsigned int __u32;
typedef __u32 u32;
typedef unsigned char u8;
typedef short s16;
typedef unsigned long long u64;
typedef double f64;
struct a { char c; } __attribute__((aligned(sizeof(kernel_ulong_t))));
struct b { char c; } __attribute__((__aligned__(__alignof__(u32))));
struct d { char c; } __attribute__((aligned(sizeof(u8) * 2)));
struct e { char c; } __attribute__((aligned(__alignof__(s16))));
struct f { char c; } __attribute__((aligned(2 * sizeof(u64))));
struct g { char c; } __attribute__((aligned(sizeof(f64))));
struct c { char x; struct a y; struct b z; struct d w; struct e v; struct f u; struct g t; };
int main(void)
{
    printf("%d %d %d %d\n", (int)sizeof(struct a), (int)_Alignof(struct a), (int)sizeof(struct b), (int)_Alignof(struct b));
    printf("%d %d %d %d %d\n", (int)_Alignof(struct d), (int)_Alignof(struct e), (int)_Alignof(struct f), (int)_Alignof(struct g), (int)sizeof(struct c));
    return 0;
}
