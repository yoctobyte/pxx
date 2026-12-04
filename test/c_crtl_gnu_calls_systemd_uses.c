/* GNU calls the systemd census asked for: exp10, dup3, copy_file_range,
   get_current_dir_name, and <sys/pidfd.h>. exp10(23) is left out on purpose:
   glibc answers 1.0000000000000001e+23, one ulp above the correctly rounded
   value pxx gives. */
#define _GNU_SOURCE 1
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/pidfd.h>
int main(void) {
  double xs[] = {0, 1, 3, 22, -1, -3, -22, 0.5, 2.5, -7.25, 100, 308, -300};
  int i, fd, a, b;
  char tmpl[] = "/tmp/pxx_cfr_XXXXXX", out[16];
  for (i = 0; i < 13; i++) printf("%.17g ", exp10(xs[i]));
  printf("\n%.9g\n", (double)exp10f(2.0f));
  fd = dup3(1, 9, O_CLOEXEC);
  printf("dup3 %d %d\n", fd, fd >= 0 ? (fcntl(fd, F_GETFD) & FD_CLOEXEC) : -1);
  a = mkstemp(tmpl);
  write(a, "copied!", 7);
  lseek(a, 0, SEEK_SET);
  b = open("/dev/null", O_WRONLY);
  printf("cfr %d\n", (int)copy_file_range(a, NULL, a, NULL, 0, 0));
  lseek(a, 0, SEEK_SET);
  memset(out, 0, sizeof out);
  read(a, out, 7);
  printf("%s\n", out);
  close(a); close(b); unlink(tmpl);
  char *d = get_current_dir_name();
  printf("%d\n", d != NULL && d[0] == '/');
  free(d);
  fd = pidfd_open(getpid(), 0);
  printf("%d %d %d %#lx\n", fd >= 0, pidfd_getpid(fd) == getpid(), pidfd_send_signal(fd, 0, NULL, 0),
         (unsigned long)PIDFD_GET_INFO);
  return 0;
}
