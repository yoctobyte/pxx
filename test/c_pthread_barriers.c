#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <errno.h>
static pthread_barrier_t b; static int sum[200], serial; static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; static int bad;
static void *w(void *a) { int id = (int)(long)a;
  for (int r = 0; r < 200; r++) {
    __sync_fetch_and_add(&sum[r], id + 1);
    int k = pthread_barrier_wait(&b);
    if (sum[r] != 10) __sync_fetch_and_add(&bad, 1);
    if (k == PTHREAD_BARRIER_SERIAL_THREAD) { pthread_mutex_lock(&m); serial++; pthread_mutex_unlock(&m); }
    pthread_barrier_wait(&b);
  } return 0; }
int main(void) { pthread_t t[4]; printf("%d\n", pthread_barrier_init(&b, 0, 0) == EINVAL); pthread_barrier_init(&b, 0, 4);
  for (long i = 0; i < 4; i++) pthread_create(&t[i], 0, w, (void *)i); for (int i = 0; i < 4; i++) pthread_join(t[i], 0);
  printf("bad %d serial %d destroy %d\n", bad, serial, pthread_barrier_destroy(&b)); }
