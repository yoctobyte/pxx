/* A C program's own alternate signal stack survives sigaction(): the
   handler of an SA_ONSTACK signal runs on IT, and the ucontext names it.
   pxx's signal runtime used to register its own stack at every install,
   over the program's (Rainyday's altstacktest).
   bug-a-the-signal-runtime-owns-the-alternate-stack-a-c-program-sets */
#define _GNU_SOURCE
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>

#define ALT 65536
static char *alt;
static volatile int on_alt, uc_ok, flags_inside;

static void handler(int sig, siginfo_t *si, void *ctx)
{
    char here;
    stack_t now;
    ucontext_t *uc = ctx;
    (void)sig; (void)si;
    on_alt = &here >= alt && &here < alt + ALT;
    uc_ok = uc->uc_stack.ss_sp == alt && uc->uc_stack.ss_size == ALT;
    sigaltstack(0, &now);
    flags_inside = now.ss_flags;
}

/* A new thread starts with no alternate stack, as under glibc (Rainyday's
   altstacktest). bug-a-the-signal-runtime-owns-the-alternate-stack-a-c-program-sets */
static void *thread_query(void *a)
{
    stack_t cur;
    (void)a;
    if (sigaltstack(0, &cur) != 0) return (void *)-1L;
    return (void *)(long)cur.ss_flags;
}

int main(void)
{
    stack_t s, old;
    struct sigaction sa;
    alt = malloc(ALT);
    s.ss_sp = alt; s.ss_size = ALT; s.ss_flags = 0;
    printf("set: %d\n", sigaltstack(&s, 0));
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = handler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigaction(SIGUSR1, &sa, 0);
    printf("kept: %d\n", sigaltstack(0, &old) == 0 && old.ss_sp == alt && old.ss_size == ALT);
    raise(SIGUSR1);
    printf("on it: %d uc_stack: %d onstack-flag: %d\n", on_alt, uc_ok, flags_inside == SS_ONSTACK);
    sa.sa_flags = SA_SIGINFO;                 /* without SA_ONSTACK: not on it */
    sigaction(SIGUSR2, &sa, 0);
    raise(SIGUSR2);
    printf("without: %d\n", on_alt);
    {
        pthread_t t;
        void *r;
        pthread_create(&t, 0, thread_query, 0);
        pthread_join(t, &r);
        printf("thread has none: %d\n", (long)r == SS_DISABLE);
    }
    return 0;
}
