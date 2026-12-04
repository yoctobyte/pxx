/* Robust and priority-inheritance mutexes, against gcc: an owner thread
   and an owner process that die holding the lock (EOWNERDEAD, consistent,
   ENOTRECOVERABLE), PI with recursion, trylock, a cond wait on a PI mutex,
   and the attribute getters. Found by Rainyday's futextest and misctest.
   feature-crtl-robust-and-pi-mutex-attributes */
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static pthread_mutex_t rm, pm;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static volatile int flag;

static void *die_holding(void *a) { pthread_mutex_lock((pthread_mutex_t *)a); return 0; }
static void *try_other(void *a) { return (void *)(long)pthread_mutex_trylock((pthread_mutex_t *)a); }
static void *signaller(void *a)
{
    (void)a;
    pthread_mutex_lock(&pm);
    flag = 1;
    pthread_cond_signal(&cv);
    pthread_mutex_unlock(&pm);
    return 0;
}

int main(void)
{
    pthread_mutexattr_t ma;
    pthread_t th;
    void *rv;
    int v, r;

    pthread_mutexattr_init(&ma);
    pthread_mutexattr_getrobust(&ma, &v);   printf("default robust %d", v);
    pthread_mutexattr_getprotocol(&ma, &v); printf(" protocol %d", v);
    pthread_mutexattr_getpshared(&ma, &v);  printf(" pshared %d\n", v);
    /* PTHREAD_PRIO_PROTECT: glibc takes it, crtl refuses it (ENOTSUP); not
       compared, and the protocol is put back either way */
    pthread_mutexattr_setprotocol(&ma, PTHREAD_PRIO_PROTECT);
    pthread_mutexattr_setprotocol(&ma, PTHREAD_PRIO_NONE);
    r = pthread_mutexattr_setrobust(&ma, 7) == EINVAL;
    printf("bad robust: %d\n", r);

    /* robust, owner thread dies */
    pthread_mutexattr_setrobust(&ma, PTHREAD_MUTEX_ROBUST);
    pthread_mutexattr_getrobust(&ma, &v);
    printf("robust attr %d\n", v);
    pthread_mutex_init(&rm, &ma);
    pthread_create(&th, 0, die_holding, &rm);
    pthread_join(th, 0);
    r = pthread_mutex_lock(&rm);
    printf("thread died: %d\n", r == EOWNERDEAD);
    printf("consistent: %d\n", pthread_mutex_consistent(&rm));
    r = pthread_mutex_unlock(&rm);
    v = pthread_mutex_lock(&rm);
    printf("unlock: %d relock: %d\n", r, v);
    printf("consistent again: %d\n", pthread_mutex_consistent(&rm) == EINVAL);
    pthread_mutex_unlock(&rm);

    /* not made consistent: unrecoverable */
    pthread_create(&th, 0, die_holding, &rm);
    pthread_join(th, 0);
    r = pthread_mutex_lock(&rm);
    printf("died again: %d\n", r == EOWNERDEAD);
    pthread_mutex_unlock(&rm);
    r = pthread_mutex_lock(&rm);
    printf("not recoverable: %d\n", r == ENOTRECOVERABLE);

    /* robust + shared, owner process dies */
    {
        pthread_mutex_t *sh = mmap(0, 4096, PROT_READ | PROT_WRITE,
                                   MAP_SHARED | MAP_ANONYMOUS, -1, 0);
        pid_t ch;
        pthread_mutexattr_setpshared(&ma, PTHREAD_PROCESS_SHARED);
        pthread_mutex_init(sh, &ma);
        ch = fork();
        if (ch == 0) { pthread_mutex_lock(sh); _exit(0); }
        waitpid(ch, 0, 0);
        r = pthread_mutex_lock(sh);
        printf("process died: %d\n", r == EOWNERDEAD);
        pthread_mutex_consistent(sh);
        pthread_mutex_unlock(sh);
        /* a fork child's own robust list works too */
        ch = fork();
        if (ch == 0) {
            int ok = pthread_mutex_lock(sh) == 0;
            pthread_mutex_unlock(sh);
            pid_t gc = fork();
            if (gc == 0) { pthread_mutex_lock(sh); _exit(0); }
            waitpid(gc, 0, 0);
            ok = ok && pthread_mutex_lock(sh) == EOWNERDEAD;
            _exit(ok ? 0 : 1);
        }
        waitpid(ch, &v, 0);
        printf("grandchild died: %d\n", WIFEXITED(v) && WEXITSTATUS(v) == 0);
    }

    /* PI, recursive */
    pthread_mutexattr_init(&ma);
    pthread_mutexattr_setprotocol(&ma, PTHREAD_PRIO_INHERIT);
    pthread_mutexattr_settype(&ma, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutexattr_gettype(&ma, &v);
    printf("type %d", v);
    pthread_mutexattr_getprotocol(&ma, &v);
    printf(" protocol %d\n", v);
    pthread_mutex_init(&pm, &ma);
    r = pthread_mutex_lock(&pm);
    v = pthread_mutex_lock(&pm);
    printf("pi: %d %d", r, v);
    printf(" %d", pthread_mutex_trylock(&pm));
    pthread_create(&th, 0, try_other, &pm);
    pthread_join(th, &rv);
    printf(" other try busy: %d", (int)(long)rv == EBUSY);
    r = pthread_mutex_unlock(&pm);
    v = pthread_mutex_unlock(&pm);
    printf(" unlocks: %d %d", r, v);
    printf(" %d", pthread_mutex_unlock(&pm));
    printf(" over-unlock: %d\n", pthread_mutex_unlock(&pm) == EPERM);

    /* cond wait on a PI mutex */
    pthread_mutex_lock(&pm);
    pthread_create(&th, 0, signaller, 0);
    while (!flag) pthread_cond_wait(&cv, &pm);
    pthread_mutex_unlock(&pm);
    pthread_join(th, 0);
    printf("cond on pi: %d\n", flag);
    {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_nsec += 20000000;
        if (ts.tv_nsec >= 1000000000) { ts.tv_sec++; ts.tv_nsec -= 1000000000; }
        pthread_mutex_lock(&pm);
        r = pthread_cond_timedwait(&cv, &pm, &ts) == ETIMEDOUT;
        v = pthread_mutex_unlock(&pm) == 0;
        printf("timedwait: %d still owned: %d\n", r, v);
    }
    return 0;
}
