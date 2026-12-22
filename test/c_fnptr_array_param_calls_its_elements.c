/* a parameter declared as an array of fn-pointers is a pointer to them, and
   `cbs[i](args)` calls the element (systemd exec-util.c) */
#include <stdio.h>
typedef int (*cb_t)(int fd, void *arg);
static int one(int fd, void *a) { (void) a; return fd + 1; }
static int two(int fd, void *a) { (void) a; return fd * 2; }
static int run(cb_t const callbacks[2], void *args[2]) { return callbacks[0](3, args[0]) + callbacks[1](5, args[1]); }
static int run2(cb_t callbacks[]) { return callbacks[1](7, NULL); }
int main(void)
{
  cb_t t[2] = { one, two };
  void *a[2] = { 0, 0 };
  printf("%d %d\n", run(t, a), run2(t));
  return 0;
}
