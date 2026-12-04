/* SPDX-License-Identifier: Zlib */
/* C runtime: getauxval (see <sys/auxv.h>). The vector is the one the kernel
   put on the initial stack after envp's NULL, as glibc reads it: the entry
   stub hands that stack to __pxx_run_initializers (src/unistd.c), which
   keeps the startup envp. Only where there is none (a shared library) is it
   read from /proc/self/auxv, which a kernel may not have (Rainyday's randtest
   got EFAULT for AT_RANDOM). A missing key is 0 with ENOENT, as glibc.
   umbrella-rainyday-user-unit-tests-built-by-pxx */
#include <sys/auxv.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

static unsigned long __pxx_auxv[2 * 64];
static int __pxx_auxv_n = -1;

extern char **__pxx_startup_envp;

static void __pxx_auxv_load(void)
{
  int fd, got = 0;
  long r;
  __pxx_auxv_n = 0;
  if (__pxx_startup_envp) {
    char **e = __pxx_startup_envp;
    unsigned long *v;
    int i;
    while (*e) e++;
    v = (unsigned long *)(e + 1);
    for (i = 0; i < 64; i++) {
      __pxx_auxv[2 * i] = v[2 * i];
      __pxx_auxv[2 * i + 1] = v[2 * i + 1];
      if (v[2 * i] == AT_NULL) break;
    }
    __pxx_auxv_n = i < 64 ? i + 1 : 64;
    return;
  }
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
