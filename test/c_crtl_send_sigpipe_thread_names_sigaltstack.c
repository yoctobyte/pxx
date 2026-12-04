/* Three crtl gaps found by Rainyday's user/ unit tests built with pxx
   (umbrella-rainyday-user-unit-tests-built-by-pxx), against gcc:
   - send() without MSG_NOSIGNAL to a closed peer raises SIGPIPE; with it,
     EPIPE and no signal (crtl forced MSG_NOSIGNAL);
   - pthread_setname_np/getname_np keep the name, for the calling thread
     and for another (they were stubs);
   - sigaltstack sets and reads back a stack, and refuses a small one and
     bad flags (it was a stub answering 0). The initial state is NOT
     compared, because pxx's signal runtime registers its own stack
     (bug-a-the-signal-runtime-owns-the-alternate-stack-a-c-program-sets). */
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static volatile sig_atomic_t pipes;
static void on_pipe(int s) { (void)s; pipes++; }

static volatile int go;
static void *worker(void *a)
{
    (void)a;
    while (!go) usleep(1000);
    return 0;
}

int main(void)
{
    int sv[2];
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_pipe;
    sigaction(SIGPIPE, &sa, 0);
    socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
    close(sv[1]);
    errno = 0;
    long r = send(sv[0], "x", 1, 0);
    printf("send: %ld %s sigpipe %d\n", r, r < 0 && errno == EPIPE ? "EPIPE" : "?", (int)pipes);
    errno = 0;
    r = send(sv[0], "x", 1, MSG_NOSIGNAL);
    printf("send nosignal: %ld %s sigpipe %d\n", r, r < 0 && errno == EPIPE ? "EPIPE" : "?", (int)pipes);
    close(sv[0]);

    char name[32];
    printf("set self: %d\n", pthread_setname_np(pthread_self(), "pxx-main"));
    printf("get self: %d '%s'\n", pthread_getname_np(pthread_self(), name, sizeof name), name);
    printf("too long: %d\n", pthread_setname_np(pthread_self(), "0123456789abcdefg") == ERANGE);
    printf("short buffer: %d\n", pthread_getname_np(pthread_self(), name, 8) == ERANGE);
    pthread_t t;
    pthread_create(&t, 0, worker, 0);
    printf("set other: %d\n", pthread_setname_np(t, "pxx-worker"));
    printf("get other: %d '%s'\n", pthread_getname_np(t, name, sizeof name), name);
    go = 1;
    pthread_join(t, 0);

    stack_t s, old;
    char *alt = malloc(65536);
    s.ss_sp = alt; s.ss_size = 1024; s.ss_flags = 0;
    printf("too small: %d\n", sigaltstack(&s, 0) == -1 && errno == ENOMEM);
    s.ss_size = 65536; s.ss_flags = 77;
    printf("bad flags: %d\n", sigaltstack(&s, 0) == -1 && errno == EINVAL);
    s.ss_flags = 0;
    printf("set: %d\n", sigaltstack(&s, 0));
    printf("read back: %d\n", sigaltstack(0, &old) == 0 && old.ss_sp == alt && old.ss_size == 65536 && old.ss_flags == 0);
    return 0;
}
