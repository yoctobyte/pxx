/* SPDX-License-Identifier: Zlib */
/* C runtime: getauxval (see <sys/auxv.h>). The vector is read once from
   /proc/self/auxv: its values are this process's own (AT_RANDOM points at
   the 16 bytes the kernel put on our stack), the same answers glibc reads
   from the stack at startup. A missing key is 0 with ENOENT, as glibc. */
#include <sys/auxv.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

static unsigned long __pxx_auxv[2 * 64];
static int __pxx_auxv_n = -1;

static void __pxx_auxv_load(void)
{
  int fd, got = 0;
  long r;
  __pxx_auxv_n = 0;
  fd = open("/proc/self/auxv", O_RDONLY | O_CLOEXEC);
  if (fd < 0) return;
  while (got < (int)sizeof(__pxx_auxv)) {
    r = read(fd, (char *)__pxx_auxv + got, sizeof(__pxx_auxv) - got);
    if (r <= 0) break;
    got += (int)r;
  }
  close(fd);
  __pxx_auxv_n = got / (int)(2 * sizeof(unsigned long));
}

unsigned long getauxval(unsigned long type)
{
  int i;
  if (__pxx_auxv_n < 0) __pxx_auxv_load();
  for (i = 0; i < __pxx_auxv_n; i++) {
    if (__pxx_auxv[2 * i] == AT_NULL) break;
    if (__pxx_auxv[2 * i] == type) return __pxx_auxv[2 * i + 1];
  }
  errno = ENOENT;
  return 0;
}
