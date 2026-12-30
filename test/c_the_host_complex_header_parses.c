/* <complex.h> was the host's (crtl ships its own now), whose bits/floatn.h asks
   __GNUC_PREREQ and __glibc_clang_prereq which compiler this is. Undefined,
   `0 (4, 3)` was a syntax error. Defining them must not claim glibc.
   bug-c-host-headers-need-gnuc-prereq */
#include <complex.h>
#include <stdio.h>
#include <string.h>
int main (void) {
  double d[2] = { 3.0, 4.0 }, e[2];
  double complex z, w; float complex f;
  memcpy (&z, d, sizeof z); w = z; memcpy (e, &w, sizeof e);
  printf ("%g %g %d %d\n", e[0], e[1], (int) sizeof z, (int) sizeof f);
#if __GNUC__ < 5
  if (__GNUC_PREREQ (4, 3) || !__GNUC_PREREQ (2, 5) || __glibc_clang_prereq (3, 9)) puts ("prereq wrong");
#ifdef __GLIBC__
  puts ("claims glibc");
#endif
#endif
  return 0;
}
