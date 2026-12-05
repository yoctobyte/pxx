/* __attribute__((ms_abi)) on a function DEFINITION (x86-64, off Windows): the
   firmware calls it, as GRUB's loader/efi/linux.c LoadFile2 member is called.
   pxx puts a Win64 entry stub at the function's address (rcx, rdx, r8, r9,
   arguments 5-6 above the shadow space; rdi, rsi and xmm6-15 preserved) in
   front of the System V body. The calls here go through ms_abi pointers, the
   way EFI calls a protocol member; pxx's own caller side is Win64 too. */
#include <stdio.h>
typedef unsigned long u64;
static u64 __attribute__((ms_abi))
six (u64 a, u64 b, u64 c, u64 d, u64 e, u64 f)
{
  return a * 100000 + b * 10000 + c * 1000 + d * 100 + e * 10 + f;
}
static int __attribute__((ms_abi)) two (int *p, int v) { *p = v + 1; return v * 2; }
struct table
{
  u64 (__attribute__((ms_abi)) *six) (u64, u64, u64, u64, u64, u64);
  int (__attribute__((ms_abi)) *two) (int *, int);
};
static struct table the_table = { six, two };
int main(void)
{
  int x = 0, r;
  struct table *t = &the_table;
  u64 v = t->six(1, 2, 3, 4, 5, 6);
  r = t->two(&x, 20);
  printf("%lu %d %d\n", v, r, x);
  return 0;
}
