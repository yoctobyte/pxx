/* getauxval reads the vector the kernel put on the initial stack, as glibc,
   not /proc/self/auxv: a kernel without that file (Rainyday's randtest got
   EFAULT for AT_RANDOM) or a hidden /proc must not change the answers.
   Also after setenv has replaced `environ`, and a missing key is ENOENT.
   Every descriptor is in use at the FIRST call, so a /proc read cannot
   open: the old crtl answered 0 for everything there.
   umbrella-rainyday-user-unit-tests-built-by-pxx */
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/resource.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    char name[32];
    int i;
    (void)argc; (void)argv;
    for (i = 0; i < 64; i++) {             /* grow the environment: environ moves */
        snprintf(name, sizeof name, "PXX_AUXV_PAD_%d", i);
        setenv(name, "x", 1);
    }
    struct rlimit rl = { 64, 64 };
    int fds[64], nfd = 0;
    setrlimit(RLIMIT_NOFILE, &rl);
    while (nfd < 64 && (fds[nfd] = dup(0)) >= 0) nfd++;
    unsigned long r = getauxval(AT_RANDOM);
    unsigned long pg = getauxval(AT_PAGESZ), uid = getauxval(AT_UID),
                  euid = getauxval(AT_EUID), sec = getauxval(AT_SECURE),
                  efn = getauxval(AT_EXECFN);
    while (nfd) close(fds[--nfd]);
    int nonzero = 0;
    if (r) for (i = 0; i < 16; i++) nonzero |= ((unsigned char *)r)[i];
    printf("random: %d\n", r != 0 && nonzero != 0);
    printf("pagesz: %d\n", pg == (unsigned long)sysconf(_SC_PAGESIZE));
    printf("uid: %d\n", uid == (unsigned long)getuid());
    printf("euid: %d\n", euid == (unsigned long)geteuid());
    printf("secure: %lu\n", sec);
    const char *fn = (const char *)efn;
    printf("execfn: %d\n", fn && strstr(fn, "c_auxv") != 0);
    errno = 0;
    unsigned long miss = getauxval(0x7fff);
    int enoent = errno == ENOENT;
    printf("missing: %lu %d\n", miss, enoent);
    return 0;
}
