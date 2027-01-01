#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <wchar.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/wait.h>
static void q1(void) { printf("q1\n"); fflush(stdout); }
static void q2(void) { printf("q2 "); }
static void ae(void) { printf("never\n"); fflush(stdout); }
static void h(int s) { (void)s; write(1, "sig\n", 4); }
int main(void) {
  printf("%d %d %d %d\n", ffsl(0), ffsl(256), ffsll(1LL << 40), ffsll(-1));
  char b[8] = "abc"; memfrob(b, 3); memfrob(b, 3); puts(b);
  wchar_t w[8]; printf("%d\n", (int)(wmempcpy(w, L"abcd", 4) - w));
  printf("%g %g %g %g\n", significand(10), significand(-0.3), drem(7, 2), gamma(5));
  printf("%.17g %.17g %g\n", nextup(1), nextdown(1), nextup(0));
  long v[] = {0, 1, 63, 64, 123456789, 2147483647, -1, -5};
  for (int i = 0; i < 8; i++) printf("%u=%s ", (unsigned)a64l(l64a(v[i])), l64a(v[i])); puts("");
  char o[] = "ro,size=10,bad=3,rw,,name=", *p = o, *val; char *const t[] = {"rw", "ro", "size", "name", 0};
  while (*p) { int r = getsubopt(&p, t, &val); printf("%d:%s ", r, val ? val : "-"); } puts("");
  char g[64]; puts(gcvt(3.14159, 3, g)); puts(gcvt(1e20, 5, g)); puts(gcvt(0.1, 30, g));
  char *c = canonicalize_file_name("/usr/../usr/./bin"); puts(c); free(c);
  sigset_t x, y, z; sigemptyset(&x); sigemptyset(&y); sigaddset(&x, 1); sigaddset(&x, 9); sigaddset(&y, 9); sigaddset(&y, 30);
  sigandset(&z, &x, &y); printf("%d%d%d ", sigismember(&z, 1), sigismember(&z, 9), sigismember(&z, 30)); sigorset(&z, &x, &y); printf("%d%d%d\n", sigismember(&z, 1), sigismember(&z, 9), sigismember(&z, 30)); fflush(stdout);
  signal(SIGUSR1, h); sighold(SIGUSR1); raise(SIGUSR1); write(1, "held\n", 5); sigrelse(SIGUSR1); sigignore(SIGUSR1); raise(SIGUSR1); siginterrupt(SIGUSR2, 1);
  dup2(1, 2); psignal(SIGTERM, "term"); psignal(SIGINT, 0);
  char fn[] = "/tmp/lockfXXXXXX"; int fd = mkstemp(fn); unlink(fn); printf("%d ", lockf(fd, F_TLOCK, 10)); fflush(stdout);
  if (fork() == 0) { int r = lockf(fd, F_TEST, 5); printf("%d %d ", r, errno == EACCES || errno == EAGAIN); r = lockf(fd, F_TLOCK, 5); printf("%d\n", r); fflush(stdout); _exit(0); }
  wait(0); printf("%d %d\n", lockf(fd, F_ULOCK, 0), lockf(fd, F_TEST, 0)); fflush(stdout);
  at_quick_exit(q1); at_quick_exit(q2); atexit(ae); quick_exit(3);
}
