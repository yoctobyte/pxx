/* Volatile locals modified between setjmp and longjmp keep their new values
   (C 7.13.2.1p3), spelled directly or through a typedef, in main and in a
   function. At -O3 pxx kept them in resident callee-saved registers, which
   longjmp restores to their setjmp-time values (10200 / 1 0).
   bug-c-volatile-is-dropped-by-the-lexer; gcc is the oracle. */
#include <stdio.h>
#include <setjmp.h>
typedef volatile int vint;
typedef vint vint2;                 /* a typedef of a volatile typedef */
static jmp_buf jb;
static int depth;
static void g(void) { if (++depth > 0) longjmp(jb, 1); }
static int f(int n) {
  vint2 a = 1; volatile long b = 2; vint c = n; int i;
  if (setjmp(jb)) return a * 10000 + (int)b * 100 + c;
  for (i = 0; i < n; i++) { a = a + i; b = b * 2; c = c - 1; }
  g();
  return -1;
}
int main(void) {
  vint x = 1; vint y = 0; int i;
  printf("%d\n", f(5));
  depth = 0;
  if (setjmp(jb)) { printf("%d %d\n", x, y); return 0; }
  x = 2;
  for (i = 0; i < 5; i++) { y = y + x; x = x + 1; }
  x = 40;
  g();
  return 0;
}
