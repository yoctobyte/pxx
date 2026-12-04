/* SPDX-License-Identifier: Zlib */
/* C runtime: process file descriptors (see <sys/pidfd.h>). Plain syscalls,
   ENOSYS where the target's table lacks them; pidfd_getpid reads the Pid:
   line of /proc/self/fdinfo/<fd>, as glibc does. */
#include <sys/pidfd.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int pidfd_open(pid_t pid, unsigned int flags)
{
#ifdef SYS_pidfd_open
  return (int)syscall(SYS_pidfd_open, (long)pid, (long)flags);
#else
  (void)pid; (void)flags; errno = ENOSYS; return -1;
#endif
}

int pidfd_getfd(int pidfd, int targetfd, unsigned int flags)
{
#ifdef SYS_pidfd_getfd
  return (int)syscall(SYS_pidfd_getfd, (long)pidfd, (long)targetfd, (long)flags);
#else
  (void)pidfd; (void)targetfd; (void)flags; errno = ENOSYS; return -1;
#endif
}

int pidfd_send_signal(int pidfd, int sig, siginfo_t *info, unsigned int flags)
{
#ifdef SYS_pidfd_send_signal
  return (int)syscall(SYS_pidfd_send_signal, (long)pidfd, (long)sig, info, (long)flags);
#else
  (void)pidfd; (void)sig; (void)info; (void)flags; errno = ENOSYS; return -1;
#endif
}

/* glibc: -1 with EBADF for a bad fd, EINVAL when fd is not a pidfd, ESRCH when
   the process is gone (the kernel reports Pid: -1 then). */
pid_t pidfd_getpid(int fd)
{
  char path[64], buf[4096];
  int f, n, i;
  long v;
  if (fd < 0) { errno = EBADF; return -1; }
  snprintf(path, sizeof path, "/proc/self/fdinfo/%d", fd);
  f = open(path, O_RDONLY | O_CLOEXEC);
  if (f < 0) { if (errno == ENOENT) errno = EBADF; return -1; }
  n = (int)read(f, buf, sizeof buf - 1);
  close(f);
  if (n <= 0) { errno = EINVAL; return -1; }
  buf[n] = 0;
  for (i = 0; i < n; i++)
    if ((i == 0 || buf[i - 1] == '\n') && strncmp(buf + i, "Pid:", 4) == 0) {
      v = strtol(buf + i + 4, 0, 10);
      if (v == -1) { errno = ESRCH; return -1; }
      if (v == 0) { errno = EREMOTE; return -1; }
      return (pid_t)v;
    }
  errno = EINVAL;
  return -1;
}
