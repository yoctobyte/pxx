/* SPDX-License-Identifier: Zlib */
/* C runtime: <sys/timerfd.h>, thin syscalls.
   feature-crtl-timerfd-and-fsuid */
#include <sys/timerfd.h>
#include <sys/syscall.h>
#include <unistd.h>

int timerfd_create(int clockid, int flags)
{
  return (int)syscall(SYS_timerfd_create, (long)clockid, (long)flags);
}

int timerfd_settime(int fd, int flags, const struct itimerspec *nv, struct itimerspec *ov)
{
  return (int)syscall(SYS_timerfd_settime, (long)fd, (long)flags, (long)nv, (long)ov);
}

int timerfd_gettime(int fd, struct itimerspec *cur)
{
  return (int)syscall(SYS_timerfd_gettime, (long)fd, (long)cur);
}
