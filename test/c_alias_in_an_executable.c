/* bug-c-an-alias-in-an-executable-becomes-a-dynamic-import
   In a whole-program build an alias (attribute or file-scope asm `a = t`) was
   left unbound: a call became a dynamic import ("symbol lookup error") and a
   data alias was refused as an undefined extern. A use now resolves to the
   target, as gcc's binding of the same address. */
#include <stdio.h>
static int impl_mul(int a, int b) { return a * b; }
int mul(int, int) __attribute__((alias("impl_mul")));
int mul2(int, int) __attribute__((weak, alias("impl_mul")));
int g_impl = 7;
extern int g_al __attribute__((alias("g_impl")));
static int shadow(int add) { return add + 1; }   /* a parameter named like an alias */
int late(int);                                    /* alias declared after the use */
int impl_add(int a, int b) { return a + b; }
__asm(".globl add\nadd = impl_add");
int add(int, int);
int main(void) {
  int (*fp)(int, int) = mul;
  g_al = 9;
  printf("%d %d %d %d %d %d %d\n", add(2, 3), mul(4, 5), fp(3, 3), mul2(2, 2), g_impl, shadow(1), late(40));
  return 0;
}
static int impl_late(int x) { return x + 2; }
int late(int) __attribute__((alias("impl_late")));
