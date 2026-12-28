/* A comma chain thousands of operands long. The C++ front end builds such
   chains (clang Targets/AArch64.cpp, a StringSwitch over every CPU feature);
   lowering recursed once per operand and overflowed the stack. */
#include <stdio.h>

#define C0 x += 1, x += 2
#define C1 C0, C0
#define C2 C1, C1
#define C3 C2, C2
#define C4 C3, C3
#define C5 C4, C4
#define C6 C5, C5
#define C7 C6, C6
#define C8 C7, C7
#define C9 C8, C8
#define C10 C9, C9
#define C11 C10, C10
#define C12 C11, C11
#define C13 C12, C12
#define C14 C13, C13

int main(void) {
  int x = 0;
  int y = (C14, x + 1);
  int z = (x++, x++, x + 1);
  printf("%d %d %d\n", x, y, z);
  return 0;
}
