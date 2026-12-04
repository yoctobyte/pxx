/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: readv/writev/preadv/pwritev.
 *
 * #ifdef ON THE SYSCALL NUMBER, not on the architecture -- see src/sched.c.
 *
 * THE OFFSET IS SPLIT LO/HI FOR preadv/pwritev, and it is not optional on a
 * 32-bit target: the kernel takes pos_l and pos_h as two separate longs on
 * EVERY architecture, 64-bit included, where pos_h is simply always 0. Passing
 * one long on a 32-bit target does not fail -- it leaves pos_h holding
 * whatever was in the register and reads at a multi-gigabyte offset, which is
 * the same shape as the fallocate loff_t split.
 */
#include <sys/uio.h>
#include <errno.h>
#include <unistd.h>
#include <sys/syscall.h>

ssize_t readv(int fd, const struct iovec *iov, int iovcnt)
{
#ifdef SYS_readv
  return (ssize_t)syscall(SYS_readv, (long)fd, (long)iov, (long)iovcnt);
#else
  (void)fd; (void)iov; (void)iovcnt;
  errno = ENOSYS;
  return -1;
#endif
}

ssize_t writev(int fd, const struct iovec *iov, int iovcnt)
{
#ifdef SYS_writev
  return (ssize_t)syscall(SYS_writev, (long)fd, (long)iov, (long)iovcnt);
#else
  (void)fd; (void)iov; (void)iovcnt;
  errno = ENOSYS;
  return -1;
#endif
}

/* The offset goes as (low, high) words. A 64-bit kernel takes ALL of it
   from the low register (pos_from_hilo shifts the high one out), so the low
   word is the whole offset cast to unsigned long: 32 bits on ILP32, all 64
   on LP64. It was masked to 32 bits everywhere, so on x86-64 an offset at
   or past 4 GiB was read from (offset mod 4 GiB).
   umbrella-rainyday-user-unit-tests-built-by-pxx */
ssize_t preadv(int fd, const struct iovec *iov, int iovcnt, off_t offset)
{
#ifdef SYS_preadv
  unsigned long long o = (unsigned long long)offset;
  return (ssize_t)syscall(SYS_preadv, (long)fd, (long)iov, (long)iovcnt,
                          (long)(unsigned long)o,
                          (long)(unsigned long)(o >> 32));
#else
  (void)fd; (void)iov; (void)iovcnt; (void)offset;
  errno = ENOSYS;
  return -1;
#endif
}

ssize_t pwritev(int fd, const struct iovec *iov, int iovcnt, off_t offset)
{
#ifdef SYS_pwritev
  unsigned long long o = (unsigned long long)offset;
  return (ssize_t)syscall(SYS_pwritev, (long)fd, (long)iov, (long)iovcnt,
                          (long)(unsigned long)o,
                          (long)(unsigned long)(o >> 32));
#else
  (void)fd; (void)iov; (void)iovcnt; (void)offset;
  errno = ENOSYS;
  return -1;
#endif
}

/* process_vm_readv/writev(2), the kernel's calls. umbrella-rainyday-user-unit-tests-built-by-pxx */
ssize_t process_vm_readv(pid_t pid, const struct iovec *local, unsigned long liovcnt,
                         const struct iovec *remote, unsigned long riovcnt,
                         unsigned long flags)
{
#ifdef SYS_process_vm_readv
  return (ssize_t)syscall(SYS_process_vm_readv, (long)pid, (long)local, (long)liovcnt,
                          (long)remote, (long)riovcnt, (long)flags);
#else
  (void)pid; (void)local; (void)liovcnt; (void)remote; (void)riovcnt; (void)flags;
  errno = ENOSYS;
  return -1;
#endif
}

ssize_t process_vm_writev(pid_t pid, const struct iovec *local, unsigned long liovcnt,
                          const struct iovec *remote, unsigned long riovcnt,
                          unsigned long flags)
{
#ifdef SYS_process_vm_writev
  return (ssize_t)syscall(SYS_process_vm_writev, (long)pid, (long)local, (long)liovcnt,
                          (long)remote, (long)riovcnt, (long)flags);
#else
  (void)pid; (void)local; (void)liovcnt; (void)remote; (void)riovcnt; (void)flags;
  errno = ENOSYS;
  return -1;
#endif
}

/* preadv2/pwritev2(2): the offset split low/high as preadv's (the kernel
   joins the halves on every arch), then the flags. */
ssize_t preadv2(int fd, const struct iovec *iov, int iovcnt, off_t offset, int flags)
{
#ifdef SYS_preadv2
  unsigned long long o = (unsigned long long)offset;
  return (ssize_t)syscall(SYS_preadv2, (long)fd, (long)iov, (long)iovcnt,
                          (long)(unsigned long)o,
                          (long)(unsigned long)(o >> 32), (long)flags);
#else
  (void)fd; (void)iov; (void)iovcnt; (void)offset; (void)flags;
  errno = ENOSYS;
  return -1;
#endif
}

ssize_t pwritev2(int fd, const struct iovec *iov, int iovcnt, off_t offset, int flags)
{
#ifdef SYS_pwritev2
  unsigned long long o = (unsigned long long)offset;
  return (ssize_t)syscall(SYS_pwritev2, (long)fd, (long)iov, (long)iovcnt,
                          (long)(unsigned long)o,
                          (long)(unsigned long)(o >> 32), (long)flags);
#else
  (void)fd; (void)iov; (void)iovcnt; (void)offset; (void)flags;
  errno = ENOSYS;
  return -1;
#endif
}
