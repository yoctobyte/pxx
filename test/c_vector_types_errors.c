typedef int v4si __attribute__ ((vector_size (16)));
typedef int v2si __attribute__ ((vector_size (8)));
typedef float v4sf __attribute__ ((vector_size (16)));
int main (void) { v4si a = { 1 }; v2si b = { 1 }; v4sf f = { 1 };
#if N == 1
  a = a + b;
#elif N == 2
  f = f % f;
#elif N == 3
  a = (v4si) 5;
#elif N == 4
  if (a) return 1;
#elif N == 5
  a = b;
#elif N == 6
  struct { int x; } s = { 1 }; a = a + s;
#elif N == 7
  long l = (long) a;
#elif N == 8
  int x[3] __attribute__ ((vector_size (16)));
#elif N == 9
  typedef int v3 __attribute__ ((vector_size (12))); v3 q;
#endif
  return a[0]; }
