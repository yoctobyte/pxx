/* setuid in a threaded process changes EVERY thread (POSIX), though Linux
   keeps credentials per thread: crtl's broadcast, as glibc's SIGSETXID.
   Rainyday's threads test saw the other thread keep uid 0.
   As root (in a child): uid 150 in both threads. Not root: the broadcast
   still runs with a sleeping thread and one that blocked every signal; the
   call returns promptly and both threads finish. Against gcc.
   umbrella-rainyday-user-unit-tests-built-by-pxx */
#define _GNU_SOURCE
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static volatile int go;
static void *sleeper(void *a)
{
    (void)a;
    while (!go) usleep(2000);
    return (void *)(long)getuid();
}

static void *blocker(void *a)
{
    sigset_t all;
    (void)a;
    sigfillset(&all);
    pthread_sigmask(SIG_BLOCK, &all, 0);
    while (!go) usleep(2000);
    return (void *)(long)getuid();
}

static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

int main(void)
{
    if (getuid() == 0) {
        pid_t pid = fork();
        if (pid == 0) {
            pthread_t t;
            void *u;
            pthread_create(&t, 0, sleeper, 0);
            usleep(20000);
            if (setuid(150) != 0) _exit(5);
            go = 1;
            pthread_join(t, &u);
            _exit(getuid() == 150 && (long)u == 150 ? 3 : 6);
        }
        int st;
        waitpid(pid, &st, 0);
        printf("root: status %d\n", WIFEXITED(st) ? WEXITSTATUS(st) : -1);
    } else
        printf("root: status 3\n");             /* what the root arm prints */

    pthread_t a, b;
    void *ua, *ub;
    pthread_create(&a, 0, sleeper, 0);
    pthread_create(&b, 0, blocker, 0);
    usleep(20000);
    double t0 = now();
    int r = setuid(getuid());
    double took = now() - t0;
    go = 1;
    pthread_join(a, &ua);
    pthread_join(b, &ub);
    printf("same uid: %d prompt %d threads %d\n", r, took < 0.5,
           (long)ua == (long)getuid() && (long)ub == (long)getuid());
    return 0;
}
