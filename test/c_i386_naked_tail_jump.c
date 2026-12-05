/* __attribute__((naked)) on i386, the shape of MicroPython's py/nlrx86.c
   nlr_push: store registers through the stack argument and `jmp` to a C
   function (in another object when built --emit-obj; then the jump goes
   through the GOT slot with eax and the flags intact). Also `call name` from
   a naked body, a target defined later in this file, and a libc function.
   feature-c-naked-functions-and-file-scope-code-asm-on-i386 */
#include <stdio.h>
#include <string.h>

typedef struct { unsigned regs[8]; } buf_t;

unsigned tail_after(buf_t *b);          /* defined below, or in the main object */
int later_local(int x);
int jump_to_puts(const char *s);
int call_then_inc(int x);

__attribute__((naked)) unsigned save_regs(buf_t *b)
{
  (void)b;   /* as nlrx86.c: no code, and gcc accepts it in a naked body */
  __asm volatile(
    "mov    4(%esp), %edx       \n"
    "mov    (%esp), %eax        \n"
    "mov    %eax, 8(%edx)       \n"
    "mov    %ebp, 12(%edx)      \n"
    "mov    %esp, 16(%edx)      \n"
    "mov    %ebx, 20(%edx)      \n"
    "mov    %edi, 24(%edx)      \n"
    "mov    %esi, 28(%edx)      \n"
    "jmp    tail_after          \n");
}

__attribute__((naked)) int jump_to_later(int x)
{
  __asm volatile("jmp later_local\n");
}

__attribute__((naked)) int jump_to_puts(const char *s)
{
  __asm volatile("jmp puts\n");
}

/* call a C function from a naked body, then add 1 to its result */
__attribute__((naked)) int call_then_inc(int x)
{
  __asm volatile(
    "push   4(%esp)             \n"
    "call   later_local         \n"
    "add    $4, %esp            \n"
    "inc    %eax                \n"
    "ret                        \n");
}

int later_local(int x) { return x * 3; }

int obj_main(void)
{
  buf_t b;
  unsigned r;
  memset(&b, 0, sizeof b);
  r = save_regs(&b);
  printf("tail %u ret-eip-set %d esp-set %d\n", r, b.regs[2] != 0, b.regs[4] != 0);
  printf("later %d call+1 %d\n", jump_to_later(7), call_then_inc(5));
  jump_to_puts("puts via naked jmp");
  return 0;
}

#ifndef PXX_OBJ_ONLY
unsigned tail_after(buf_t *b) { return b->regs[4] == 0 ? 0 : 42;   /* the saved esp: set by any compiler */ }
int main(void) { return obj_main(); }
#endif
