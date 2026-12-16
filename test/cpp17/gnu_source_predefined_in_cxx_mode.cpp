// g++ predefines _GNU_SOURCE in C++ mode. Without it glibc hides GNU
// declarations libstdc++ relies on: std::condition_variable::wait_until
// on steady_clock met an undeclared pthread_cond_clockwait
// (bits/std_mutex.h).
#include <cstdio>
#include <pthread.h>
#include <string.h>
int main()
{
#ifndef _GNU_SOURCE
  std::puts("no _GNU_SOURCE");
  return 1;
#endif
  int (*cw)(pthread_cond_t *, pthread_mutex_t *, clockid_t, const struct timespec *) = pthread_cond_clockwait;
  const char *base = basename("/a/b/c");   // the GNU basename of string.h
  std::printf("%d %s\n", cw != nullptr, base);
  return 0;
}
