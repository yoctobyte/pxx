/* gone() exists nowhere: the program starts only if the call was dropped, as
   gcc does. bug-c-a-branch-dead-after-and-zero-is-kept-again */
#include <stdio.h>
extern void gone(void);
static int f(int x) { x &= 0; if (x) gone(); return x; }
static int g(int x) { x = x & 0; if (x) gone(); return x; }
static int h(int x, _Bool b) { b = 0; if (b) gone(); x &= 0; if (x && b) gone(); return x + b; }
int main(void) { printf("%d %d %d\n", f(3), g(4), h(5, 1)); return 0; }
