/* gmp.h asks for gnu_inline only under __GNUC_STDC_INLINE__
   (bug-c-gnuc-stdc-inline-is-not-defined); part 2: c_gnuc_stdc_inline_2.c */
#include <stdio.h>
/* gmp.h's test: which inline the header must ask for */
#if defined (__GNUC_STDC_INLINE__)
#define XI extern __inline__ __attribute__ ((__gnu_inline__))
#else
#define XI extern __inline__
#endif
XI int twice (int x) { return 2 * x; }
int other (int);
int main (void) {
#ifdef __GNUC_STDC_INLINE__
  puts ("stdc");
#endif
#ifdef __GNUC_GNU_INLINE__
  puts ("gnu");
#endif
  printf ("%d %d\n", twice (4), other (5)); return 0; }
