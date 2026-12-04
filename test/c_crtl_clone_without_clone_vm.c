/* clone() for a child in its own address space (no CLONE_VM): fn runs in
   the child, its return is the exit status, the child's writes stay in the
   child. CLONE_VM is refused (EINVAL) instead of being run wrongly.
   systemd's safe_clone(). The CLONE_VM line is pxx-only: glibc runs it. */
#define _GNU_SOURCE 1
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <sys/wait.h>
#include <unistd.h>
static int shared = 1;
static int child(void *arg) { shared = 99; return *(int *)arg + shared; }
int main(void) {
  static char stk[65536];
  int v = 7, st = 0;
  pid_t p = clone(child, stk + sizeof stk, SIGCHLD, &v);
  if (p < 0) { perror("clone"); return 1; }
  pid_t w = waitpid(p, &st, 0);
  printf("%d %d %d %d\n", w == p, WIFEXITED(st), WEXITSTATUS(st), shared);
  errno = 0;
  int r = clone(child, stk + sizeof stk, CLONE_VM | SIGCHLD, &v);
  if (r > 0) { waitpid(r, &st, 0); printf("vm ran\n"); }
  else printf("vm %d\n", r < 0);
  return 0;
}
