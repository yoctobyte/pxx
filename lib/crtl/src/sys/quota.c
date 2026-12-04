/* SPDX-License-Identifier: Zlib */
/* C runtime: quotactl(2) (see <sys/quota.h>), a plain syscall; ENOSYS where
   the target's table lacks it. */
#include <sys/quota.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <errno.h>

int quotactl(int cmd, const char *special, int id, char *addr)
{
#ifdef SYS_quotactl
  return (int)syscall(SYS_quotactl, (long)cmd, special, (long)id, addr);
#else
  (void)cmd; (void)special; (void)id; (void)addr; errno = ENOSYS; return -1;
#endif
}
