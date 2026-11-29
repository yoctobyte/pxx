/* SPDX-License-Identifier: Zlib */
/* The system limits glibc's <limits.h> gives on Linux (LINE_MAX,
   HOST_NAME_MAX, ...), and the GNU calls systemd uses: gettid, syncfs,
   close_range, renameat2 (RENAME_NOREPLACE / RENAME_EXCHANGE), with
   AT_NO_AUTOMOUNT/AT_RECURSIVE and the waitid option bits. argv[1] is a
   scratch directory. Row c_gnulim26, against gcc.
   feature-crtl-limits-h-system-limits
   feature-crtl-gettid-syncfs-close-range-renameat2 */
#define _GNU_SOURCE 1
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>

static void put(const char *dir, const char *name, const char *text)
{
    char p[512];
    FILE *f;
    snprintf(p, sizeof p, "%s/%s", dir, name);
    f = fopen(p, "w");
    if (f) { fputs(text, f); fclose(f); }
}

static void show(const char *dir, const char *name)
{
    char p[512], b[64] = { 0 };
    FILE *f;
    snprintf(p, sizeof p, "%s/%s", dir, name);
    f = fopen(p, "r");
    if (!f) { printf("%s: absent\n", name); return; }
    if (!fgets(b, sizeof b, f)) b[0] = 0;
    fclose(f);
    printf("%s: %s\n", name, b);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "/tmp";
    char buf[HOST_NAME_MAX + 1];
    int fd, r, e;

    printf("%d %d %d %d %d %d\n", LINE_MAX, HOST_NAME_MAX, LOGIN_NAME_MAX, TTY_NAME_MAX,
           NGROUPS_MAX, PIPE_BUF);
    printf("%d %d %d %d %d %d %d %d\n", BC_BASE_MAX, BC_DIM_MAX, BC_SCALE_MAX, BC_STRING_MAX,
           COLL_WEIGHTS_MAX, EXPR_NEST_MAX, CHARCLASS_NAME_MAX, RE_DUP_MAX);
    printf("%d %d %d %d %d %d %d %ld %d\n", MAX_CANON, MAX_INPUT, XATTR_NAME_MAX,
           XATTR_SIZE_MAX, XATTR_LIST_MAX, RTSIG_MAX, MQ_PRIO_MAX, (long)DELAYTIMER_MAX,
           AIO_PRIO_DELTA_MAX);
    printf("sizeof buf %d\n", (int)sizeof buf);
    printf("AT %#x %#x W %#x %#x %#x CR %#x %#x RN %d %d %d\n", AT_NO_AUTOMOUNT, AT_RECURSIVE,
           WSTOPPED, WEXITED, WNOWAIT, CLOSE_RANGE_UNSHARE, CLOSE_RANGE_CLOEXEC,
           RENAME_NOREPLACE, RENAME_EXCHANGE, RENAME_WHITEOUT);

    /* the main thread's tid is the process id */
    printf("gettid==getpid %d\n", gettid() == getpid());

    fd = open(dir, O_RDONLY);
    r = syncfs(fd);
    printf("syncfs %d\n", r);
    r = syncfs(-1); e = errno;
    printf("syncfs(-1) %d %s\n", r, e == EBADF ? "EBADF" : "?");
    close(fd);

    /* close_range over two freshly opened descriptors */
    {
        int a = open(dir, O_RDONLY), b = dup(a), lo = a < b ? a : b, hi = a < b ? b : a;
        r = close_range((unsigned)lo, (unsigned)hi, 0);
        printf("close_range %d", r);
        r = fcntl(lo, F_GETFD); e = errno;
        printf(" after %d %s\n", r, e == EBADF ? "EBADF" : "?");
        r = close_range(5, 4, 0); e = errno;
        printf("close_range(5,4) %d %s\n", r, e == EINVAL ? "EINVAL" : "?");
    }

    /* renameat2 */
    put(dir, "rn_a", "A");
    put(dir, "rn_b", "B");
    r = renameat2(AT_FDCWD, "/nonexistent-dir/x", AT_FDCWD, "/nonexistent-dir/y", 0); e = errno;
    printf("renameat2 missing %d %s\n", r, e == ENOENT ? "ENOENT" : "?");
    {
        char a[512], b[512], c[512];
        snprintf(a, sizeof a, "%s/rn_a", dir);
        snprintf(b, sizeof b, "%s/rn_b", dir);
        snprintf(c, sizeof c, "%s/rn_c", dir);
        r = renameat2(AT_FDCWD, a, AT_FDCWD, b, RENAME_NOREPLACE); e = errno;
        printf("noreplace onto existing %d %s\n", r, e == EEXIST ? "EEXIST" : "?");
        r = renameat2(AT_FDCWD, a, AT_FDCWD, b, RENAME_EXCHANGE);
        printf("exchange %d\n", r);
        show(dir, "rn_a"); show(dir, "rn_b");
        r = renameat2(AT_FDCWD, a, AT_FDCWD, c, RENAME_NOREPLACE);
        printf("noreplace onto new %d\n", r);
        show(dir, "rn_a"); show(dir, "rn_c");
        unlink(b); unlink(c);
    }
    return 0;
}
