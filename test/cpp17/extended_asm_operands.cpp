// SPDX-License-Identifier: Zlib
// Extended asm with operands in a C++ function: the operands are C++
// expressions and must reach the C stage as expressions. The frontend
// emitted the whole statement as one string ("expected an instruction").
// gcc's driver-i386.cc reads cpuid this way. Compared with g++.
#include <cstdio>

static void cpuid (unsigned leaf, unsigned *a, unsigned *b, unsigned *c, unsigned *d)
{
  __asm__ ("cpuid\n\t" : "=a" (*a), "=b" (*b), "=c" (*c), "=d" (*d) : "0" (leaf));
}

int main ()
{
  unsigned a, b, c, d, regs[4], x = 5, y;
  cpuid (0, &a, &b, &c, &d);
  __asm__ __volatile__ ("cpuid" : "=a" (regs[0]), "=b" (regs[1]), "=c" (regs[2]), "=d" (regs[3])
                        : "0" (0), "2" (0));
  __asm__ ("lea 1(%[in]), %[out]" : [out] "=r" (y) : [in] "r" (x) : "cc");
  __asm__ volatile ("nop");
  std::printf ("%d %d %u\n", a == regs[0], b == regs[1], y);
  return 0;
}
