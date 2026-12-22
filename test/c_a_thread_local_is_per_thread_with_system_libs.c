/* the C twin, --system-libs: libc's TLS through fs.
   bug-a-a-c-thread-local-is-shared-by-threads-libc-makes */
#include <pthread.h>
#include <stdio.h>
__thread int a = 5; static __thread long arr[3] = { 1, 2, 3 };
struct P { int x, y; }; __thread struct P p = { 7, 8 };
static int s[4];
static void *pt (void *v) { static __thread int k = 9; s[0] = a++; s[1] = arr[2]; s[2] = p.y; s[3] = k++; arr[2] = 0; p.y = 0; return v; }
int main (void) {
  pthread_t h; a = 50; arr[2] = 60; p.y = 70; int i;
  for (i = 0; i < 2; i++) { pthread_create (&h, 0, pt, 0); pthread_join (h, 0); printf ("%d %d %d %d\n", s[0], s[1], s[2], s[3]); }
  printf ("%d %ld %d\n", a, arr[2], p.y); return 0;
}
