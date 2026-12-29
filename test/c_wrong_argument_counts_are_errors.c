/* a call with too many or too few arguments; `f()` and an old-style definition take any.
   Each CASE is an error; without one it compiles and runs. */
#include <stdio.h>
int old(a, b) int a, b; { return a; }
int any();
typedef int (*F)(int, int);
static int two(int a, int b) { return a + b; }
int main(void) { F f = two; int (*u)() = (int (*)())two; 
#if CASE == 1
  two(1);
#elif CASE == 2
  two(1, 2, 3);
#elif CASE == 3
  f(1);
#elif CASE == 4
  (*f)(1, 2, 3);
#elif CASE == 5
  puts();
#elif CASE == 6
  puts("a", "b");
#endif
  printf("%d %d %d %d\n", old(1), any(1, 2, 3), u(3, 4), f(1, 2)); return 0; }
int any(int a, int b, int c) { return a + b + c; }
