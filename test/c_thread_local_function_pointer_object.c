/* A `static __thread` FUNCTION POINTER with no initialiser, in an object
   linked by pxx: each thread's copy is its own. It used to stay in .bss, and
   the local-exec reference refused the link ("a local-exec __thread variable
   is not in .tdata"), crtl's ftw.c included: every --shared-runtime
   --threadsafe link failed.
   bug-c-a-thread-local-function-pointer-stays-in-bss */
#include <pthread.h>
#include <stdio.h>

static __thread int (*fp)(int);

static int twice(int x) { return 2 * x; }
static int thrice(int x) { return 3 * x; }

static void *worker(void *a)
{
    (void)a;
    long none = fp == 0;
    fp = thrice;
    return (void *)(none * 100 + fp(7));
}

int main(void)
{
    pthread_t t;
    void *r;
    fp = twice;
    pthread_create(&t, 0, worker, 0);
    pthread_join(t, &r);
    printf("thread: %ld\n", (long)r);
    printf("main: %d\n", fp(7));
    return 0;
}
