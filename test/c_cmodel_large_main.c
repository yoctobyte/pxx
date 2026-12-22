#include <stdio.h>
int x = 7, arr[10];
struct pt { int a, b; } pt = { 1, 2 };
char *name = "pxx";
void g(void) { arr[1]++; }
int f(void); int *addr_x(void); void set(int); int name0(void); int has_maybe(void);
void (*fn(void))(void);
int main(void)
{
  arr[2] = 5;
  printf("%d ", f());
  printf("%d ", addr_x() == &x);
  set(4);
  printf("%d %d %d %d ", x, arr[4], pt.a, arr[1]);
  fn()();
  printf("%d %c %d\n", arr[1], name0(), has_maybe());
  return 0;
}
