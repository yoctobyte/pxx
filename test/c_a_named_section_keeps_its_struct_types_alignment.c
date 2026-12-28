/* A global in a named section keeps the alignment its struct TYPE asks
   for, not only the size's natural one (at most 8). Linux's
   `struct fpstate init_fpstate __ro_after_init` is 64-aligned by its type;
   pxx put it at 8 mod 16 and fxrstor of it faulted. Each pair of objects
   below shares a section, so the second is placed after the first. */
#include <stdio.h>

struct fps { unsigned int size; unsigned long feat; char regs[512]; } __attribute__((__aligned__(64)));
struct small { long a; };
struct s16 { long a; } __attribute__((aligned(16)));

struct small first __attribute__((section(".data.pxxalign")));
struct fps second __attribute__((section(".data.pxxalign"))) = { 1, 2, { 3 } };
char pad __attribute__((section(".data.pxxalign2"))) = 1;
struct s16 third __attribute__((section(".data.pxxalign2"))) = { 5 };
struct s16 arr[2] __attribute__((section(".data.pxxalign2")));

int main(void)
{
    printf("%d %d %d %d %u\n",
           (int)((unsigned long)&second % 64), (int)((unsigned long)&third % 16),
           (int)((unsigned long)&arr[0] % 16), (int)(sizeof(struct fps) % 64),
           second.size + (unsigned)third.a);
    return 0;
}
