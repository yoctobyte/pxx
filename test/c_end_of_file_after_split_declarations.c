/* Splitting `extern int a, b, c;` moved the end of the file, and its last
   declarations were skipped: the false assertion compiled. */
#include <stdio.h>
typedef int fn(int);
extern int a0, b0, c0;
extern int a1, b1, c1;
extern int a2, b2, c2;
extern int a3, b3, c3;
extern int a4, b4, c4;
extern int a5, b5, c5;
extern int a6, b6, c6;
extern int a7, b7, c7;
extern int a8, b8, c8;
extern int a9, b9, c9;
extern int a10, b10, c10;
extern int a11, b11, c11;
fn f1, f2;
int main(void) { extern int last(void); extern int lastv; printf("%d %d %d\n", last(), lastv, f1(2)); return 0; }
int f1(int x) { return x; }
int last(void) { return 5; }
int lastv = 7;
#ifdef BAD
_Static_assert(sizeof(int) == 3, "must fail");
#endif
