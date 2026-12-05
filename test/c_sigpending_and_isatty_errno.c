/* sigpending() reports a blocked, raised signal; isatty() on an open
   non-terminal sets ENOTTY, on a closed descriptor EBADF, as glibc. Rainyday
   user/rtsigtest.c and user/ttytest.c.
   bug-crtl-sigpending-missing-and-isatty-leaves-errno */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const char *en(int e)
{
    return e == ENOTTY ? "ENOTTY" : e == EBADF ? "EBADF" : e == 0 ? "0" : "other";
}

int main(void)
{
    sigset_t blk, pend;
    int p[2], fd, r, e;
    sigemptyset(&blk);
    sigaddset(&blk, SIGUSR1);
    sigprocmask(SIG_BLOCK, &blk, 0);
    sigemptyset(&pend);
    r = sigpending(&pend);
    printf("before: %d %d\n", r, sigismember(&pend, SIGUSR1));
    raise(SIGUSR1);
    r = sigpending(&pend);
    printf("after: %d %d %d\n", r, sigismember(&pend, SIGUSR1), sigismember(&pend, SIGUSR2));

    pipe(p);
    errno = 0; r = isatty(p[0]); e = errno;
    printf("pipe: %d %s\n", r, en(e));
    fd = open("/dev/null", O_RDONLY);
    errno = 0; r = isatty(fd); e = errno;
    printf("null: %d %s\n", r, en(e));
    close(fd);
    errno = 0; r = isatty(fd); e = errno;
    printf("closed: %d %s\n", r, en(e));
    return 0;
}
