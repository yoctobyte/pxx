/* A C function that returns twice without being pxx's own setjmp (the shape of
   MicroPython's nlr_push: a naked body that saves esp and tail-jumps), with a
   3-argument call between the first return and the jump back. i386 restored
   the caller's esp from a slot below the argument area, which that call had
   overwritten. bug-a-i386-a-c-call-that-returns-twice-restores-esp-from-a-reused-slot */
#include <stdio.h>
typedef struct { unsigned regs[8]; } buf_t;
static buf_t *top;
static int depth;
unsigned push_tail(buf_t *b) { top = b; return 0; }
__attribute__((naked)) unsigned push(buf_t *b)
{
  (void)b;
  __asm volatile(
    "mov    4(%esp), %edx       \n"
    "mov    (%esp), %eax        \n"
    "mov    %eax, 8(%edx)       \n"
    "mov    %ebp, 12(%edx)      \n"
    "mov    %esp, 16(%edx)      \n"
    "mov    %ebx, 20(%edx)      \n"
    "mov    %edi, 24(%edx)      \n"
    "mov    %esi, 28(%edx)      \n"
    "jmp    push_tail           \n");
}
__attribute__((noinline)) void jump(void)
{
  __asm volatile(
    "mov    %0, %%edx           \n"
    "mov    28(%%edx), %%esi    \n"
    "mov    24(%%edx), %%edi    \n"
    "mov    20(%%edx), %%ebx    \n"
    "mov    16(%%edx), %%esp    \n"
    "mov    12(%%edx), %%ebp    \n"
    "mov    8(%%edx), %%eax     \n"
    "mov    %%eax, (%%esp)      \n"
    "xor    %%eax, %%eax        \n"
    "inc    %%al                \n"
    "ret                        \n"
    : : "r" (top) : "memory");
  __builtin_unreachable();
}
static int three(int a, int b, int c) { depth += a + b + c; return depth; }
int main(void)
{
  buf_t b;
  if (push(&b) == 0) {
    three(1, 2, 3);
    jump();
  } else {
    printf("came back, depth %d\n", depth);
  }
  printf("done\n");
  return 0;
}
