/* What a crtl implementation includes for itself is not the program's until
   the program includes it too. */
#include <stdio.h>
#ifdef _POSIX_VERSION
#error stdio.h defined _POSIX_VERSION
#endif
#ifdef SYS_read
#error stdio.h defined SYS_read
#endif
#ifdef WEXITSTATUS
#define HAD_WAIT 1
#endif
#define O_RDONLY 77
static int mine = O_RDONLY;
#undef O_RDONLY
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <stdlib.h>
#include <limits.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <sys/syscall.h>
#include <stddef.h>
#if !defined (_POSIX_VERSION) || _POSIX_VERSION < 200112L
#error unistd.h did not define _POSIX_VERSION
#endif
int main (void)
{
  char *p = NULL; struct stat st; struct timeval tv; sigset_t s; time_t t = 0;
  int fd = open ("/dev/null", O_RDONLY), st2 = 256;
  sigemptyset (&s); gettimeofday (&tv, 0);
  printf ("%d %d %d %d\n", mine, O_RDONLY, fd >= 0, p == NULL);
  printf ("%d %d %d %d %d\n", SEEK_SET, SEEK_END, STDIN_FILENO, SIGKILL, EINTR);
  printf ("%d %d %d %d\n", INT_MAX, S_ISDIR (S_IFDIR), WEXITSTATUS (st2), (int) CLOCK_MONOTONIC);
  printf ("%d %d %d\n", (int) SYS_getpid > 0, EXIT_FAILURE, (int) offsetof (struct timeval, tv_usec));
  return fstat (fd, &st) || !S_ISCHR (st.st_mode) || t;
}
