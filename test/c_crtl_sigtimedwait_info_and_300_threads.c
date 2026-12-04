/* Two crtl gaps found by Rainyday's unit tests built with pxx
   (umbrella-rainyday-user-unit-tests-built-by-pxx), against gcc:
   - sigtimedwait/sigwaitinfo fill the caller's siginfo_t (sigtimedwait
     passed NULL to the kernel; sigwaitinfo did not exist);
   - 300 threads alive at once (the registry was a fixed 64, so the 65th
     pthread_create gave EAGAIN). And PR_GET_TID_ADDRESS is defined. */
#define _GNU_SOURCE
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define NTHREAD 300
static volatile int go;
static void *waiter(void *a)
{
    while (!go) usleep(1000);
    return a;
}

int main(void)
{
    sigset_t set;
    siginfo_t si;
    struct timespec ts = { 5, 0 };
    sigemptyset(&set);
    sigaddset(&set, SIGCHLD);
    sigaddset(&set, SIGUSR1);
    sigprocmask(SIG_BLOCK, &set, 0);
    pid_t pid = fork();
    if (pid == 0) _exit(7);
    memset(&si, 0, sizeof si);
    int r = sigtimedwait(&set, &si, &ts);
    printf("sigtimedwait: %d signo %d pid-ok %d status %d code-exited %d\n", r == SIGCHLD,
           si.si_signo == SIGCHLD, si.si_pid == pid, si.si_status, si.si_code == CLD_EXITED);
    waitpid(pid, 0, 0);
    kill(getpid(), SIGUSR1);
    memset(&si, 0, sizeof si);
    r = sigwaitinfo(&set, &si);
    printf("sigwaitinfo: %d signo %d user %d pid-ok %d\n", r == SIGUSR1, si.si_signo == SIGUSR1,
           si.si_code == SI_USER, si.si_pid == getpid());

    pthread_t t[NTHREAD];
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setstacksize(&a, 65536);
    int made = 0, rc = 0;
    for (; made < NTHREAD; made++)
        if ((rc = pthread_create(&t[made], &a, waiter, (void *)(long)made)) != 0) break;
    go = 1;
    long sum = 0;
    for (int i = 0; i < made; i++) {
        void *v;
        pthread_join(t[i], &v);
        sum += (long)v;
    }
    printf("threads: made %d rc %d sum %ld\n", made, rc, sum);
    printf("PR_GET_TID_ADDRESS %d\n", PR_GET_TID_ADDRESS);
    return 0;
}
