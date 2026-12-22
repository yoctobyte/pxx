// std::thread and pthread_create threads of a linked executable each get their
// own copy, with its initial value. They shared the main thread's, silently.
// bug-a-a-c-thread-local-is-shared-by-threads-libc-makes
#include <thread>
#include <cstdio>
#include <pthread.h>
thread_local int a = 5;
static thread_local long arr[3] = { 1, 2, 3 };
struct P { int x, y; };
thread_local P p = { 7, 8 };
thread_local char *str;
struct D { int v; D () : v (40) {} };
thread_local D d;
static int seen[2][6]; static const void *adr[3];
static void body (int i) {
  seen[i][0] = a++; seen[i][1] = (int) arr[2]; arr[2] += 10;
  seen[i][2] = p.y; p.y = 100 + i; seen[i][3] = str == nullptr; static char c; str = &c;
  seen[i][4] = d.v; d.v++; seen[i][5] = a; adr[i] = &a;
}
static void *pt (void *) { body (1); return nullptr; }
int main () {
  a = 50; arr[2] = 60; p.y = 70; static char m; str = &m; d.v = 90; adr[2] = &a;
  std::thread t (body, 0); t.join ();
  pthread_t h; pthread_create (&h, nullptr, pt, nullptr); pthread_join (h, nullptr);
  for (int i = 0; i < 2; i++) std::printf ("%d %d %d %d %d %d\n", seen[i][0], seen[i][1], seen[i][2], seen[i][3], seen[i][4], seen[i][5]);
  std::printf ("%d %ld %d %d %d %d\n", a, arr[2], p.y, str == &m, d.v, adr[0] != adr[2] && adr[1] != adr[2]);
}
