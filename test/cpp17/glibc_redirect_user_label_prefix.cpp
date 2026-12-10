// glibc redirects strtoul to __isoc23_strtoul under _GNU_SOURCE through
// __REDIRECT, whose __ASMNAME stringizes __USER_LABEL_PREFIX__ in front of the
// label. g++ predefines it empty; undefined, the call bound to
// __USER_LABEL_PREFIX____isoc23_strtoul (gcc's cc1 link).
#define _GNU_SOURCE 1
#include <stdlib.h>
#include <stdio.h>
int main () { printf ("%lu %ld\n", strtoul ("123", 0, 10), strtol ("-7", 0, 10)); return 0; }
