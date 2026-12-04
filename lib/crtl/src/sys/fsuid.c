/* SPDX-License-Identifier: Zlib */
/* C runtime: <sys/fsuid.h>. i386 has 16-bit setfsuid at 138/139; the
   32-bit ids are setfsuid32/setfsgid32. feature-crtl-timerfd-and-fsuid */
#include <sys/fsuid.h>
#include <sys/syscall.h>
#include <unistd.h>

int setfsuid(uid_t uid)
{
#ifdef SYS_setfsuid32
  return (int)syscall(SYS_setfsuid32, (long)uid);
#else
  return (int)syscall(SYS_setfsuid, (long)uid);
#endif
}

int setfsgid(gid_t gid)
{
#ifdef SYS_setfsgid32
  return (int)syscall(SYS_setfsgid32, (long)gid);
#else
  return (int)syscall(SYS_setfsgid, (long)gid);
#endif
}
