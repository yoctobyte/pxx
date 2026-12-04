/* <ftw.h> (new), struct clone_args and siginfo's SIGSYS fields, found by
   Rainyday's fuzz, pidtest and seccomptest built with pxx; against gcc.
   The tree is walked in readdir order, the same for both builds on one
   file system. umbrella-rainyday-user-unit-tests-built-by-pxx */
#define _GNU_SOURCE
#include <fcntl.h>
#include <ftw.h>
#include <linux/sched.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char root[64];
static const char *rel(const char *p) { return p + strlen(root); }

static int show(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)st;
    printf("  %d L%d b%d %s\n", flag, f->level, f->base - (int)strlen(root), rel(p));
    return 0;
}

static int skipper(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)st; (void)f;
    printf("  %d %s\n", flag, rel(p));
    if (flag == FTW_D && strstr(p, "/a") && !strstr(p, "/a/")) return FTW_SKIP_SUBTREE;
    return FTW_CONTINUE;
}

static int stopper(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)st; (void)flag; (void)f;
    return strstr(p, "/b") ? 42 : 0;
}

static int old(const char *p, const struct stat *st, int flag)
{
    (void)st;
    printf("  %d %s\n", flag, rel(p));
    return 0;
}

static void mk(const char *sub, int dir)
{
    char p[128];
    snprintf(p, sizeof p, "%s%s", root, sub);
    if (dir) mkdir(p, 0755);
    else close(open(p, O_CREAT | O_WRONLY, 0644));
}

static void rmtree_cb_dummy(void) {}

static int rm1(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)st; (void)f;
    return flag == FTW_DP ? rmdir(p) : unlink(p);
}

int main(void)
{
    char t[] = "/tmp/crtl_ftw_XXXXXX";
    char p[128], q[128];
    rmtree_cb_dummy();
    if (!mkdtemp(t)) return 1;
    snprintf(root, sizeof root, "%s", t);
    mk("/a", 1); mk("/a/x", 0); mk("/b", 0);
    snprintf(p, sizeof p, "%s/b", root); snprintf(q, sizeof q, "%s/ln", root);
    symlink(p, q);
    snprintf(q, sizeof q, "%s/dang", root);
    symlink("/nonexistent/crtl_ftw", q);

    puts("phys:");      nftw(root, show, 8, FTW_PHYS);
    puts("follow:");    nftw(root, show, 8, 0);
    puts("depth:");     nftw(root, show, 8, FTW_DEPTH | FTW_PHYS);
    puts("actionretval:"); nftw(root, skipper, 8, FTW_ACTIONRETVAL | FTW_PHYS);
    printf("stop: %d\n", nftw(root, stopper, 8, FTW_PHYS));
    puts("ftw:");       ftw(root, old, 8);
    printf("rm: %d\n", nftw(root, rm1, 8, FTW_DEPTH | FTW_PHYS));
    printf("gone: %d\n", access(root, F_OK) != 0);

    printf("sigsys: %d %d %d\n", (int)offsetof(siginfo_t, si_call_addr),
           (int)offsetof(siginfo_t, si_syscall), (int)offsetof(siginfo_t, si_arch));
    printf("clone_args: %d %d %d\n", (int)sizeof(struct clone_args),
           (int)offsetof(struct clone_args, exit_signal), (int)offsetof(struct clone_args, cgroup));
    return 0;
}
