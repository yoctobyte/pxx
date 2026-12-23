struct S { int a; };
#if N == 1
typedef S vs __attribute__ ((vector_size (16)));
#elif N == 2
typedef int v3 __attribute__ ((vector_size (12)));
#elif N == 3
typedef int v4 __attribute__ ((vector_size (16))); typedef int v8 __attribute__ ((vector_size (32))); v4 a; v8 b; void f () { a + b; }
#elif N == 4
typedef int v4 __attribute__ ((vector_size (16))); v4 a; int f () { if (a) return 1; return 0; }
#elif N == 5
typedef int v4 __attribute__ ((vector_size (16))); typedef int v2 __attribute__ ((vector_size (8))); v4 a; v2 b; void f () { a = b; }
#elif N == 6
typedef int v4 __attribute__ ((vector_size (16))); v4 a; int f () { int i = a; return i; }
#elif N == 7
typedef int v4 __attribute__ ((vector_size (16))); void g (v4); void f () { g (3); }
#elif N == 8
typedef int v4 __attribute__ ((vector_size (16))); v4 a = { 1, 2, 3, 4, 5 };
#elif N == 9
typedef int v4 __attribute__ ((vector_size (16))); typedef float f4 __attribute__ ((vector_size (16))); v4 a; f4 b; void f () { b = a; }
#endif
int main () { return 0; }
