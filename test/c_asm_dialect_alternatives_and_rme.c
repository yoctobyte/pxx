/* gcc's longlong.h: {att|intel} alternatives in an extended template, and the
   constraint "rme". bug-gcc15-end-to-end-build-first-blockers */
#include <stdio.h>
typedef unsigned long U;
int main (void) {
  U h, l, ah = 1, al = ~0ul, bh = 2, bl = 3, q, r;
  __asm__ ("add{q} {%5,%1|%1,%5}\n\tadc{q} {%3,%0|%0,%3}" : "=r" (h), "=&r" (l) : "%0" (ah), "rme" (bh), "%1" (al), "rme" (bl));
  printf ("%lu %lu\n", h, l);
  __asm__ ("sub{q} {%5,%1|%1,%5}\n\tsbb{q} {%3,%0|%0,%3}" : "=r" (h), "=&r" (l) : "0" (bh), "rme" (ah), "1" (bl), "rme" (al));
  printf ("%lu %lu\n", h, l);
  __asm__ ("mul{q} %3" : "=a" (l), "=d" (h) : "%0" (al), "rm" (al)); printf ("%lu %lu\n", h, l);
  __asm__ ("div{q} %4" : "=a" (q), "=d" (r) : "0" (al), "1" (3ul), "rm" (7ul)); printf ("%lu %lu\n", q, r);
  return 0; }
