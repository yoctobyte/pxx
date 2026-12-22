/* typedefs of vector types that nothing uses are accepted
   (bug-c-vector-size-is-silently-ignored) */
#include <stdio.h>
typedef char v16qi __attribute__ ((__vector_size__ (16)));
typedef v16qi two;
typedef __attribute__ ((vector_size (8))) int v2si;
typedef struct { v2si m; } holder;
int main (void) { typedef float v4 __attribute__ ((vector_size (16))); puts ("ok"); return 0; }
