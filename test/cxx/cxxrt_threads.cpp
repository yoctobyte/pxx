// The oracle for test/c_cxxrt_threads.c: four threads throw and catch at
// once, nested, each with a destructor to run on the way; every thread must
// see only its own exceptions. Prints a sorted summary so the threads'
// interleaving does not matter.
#include <cstdio>
#include <pthread.h>
#include <stdexcept>

static int sums[4], dtors[4];

struct Guard {
  int t;
  ~Guard() { dtors[t]++; }
};

static void work(int t, int i)
{
  Guard g{t};
  if (i % 3 == 0) throw t * 1000 + i;
  if (i % 3 == 1) throw std::runtime_error("r");
}

static void *run(void *arg)
{
  int t = (int)(long)arg;
  for (int i = 0; i < 20000; i++) {
    try {
      try { work(t, i); }
      catch (std::exception &) { sums[t] += 1; throw; }
    }
    catch (int v) { sums[t] += v - t * 1000 - i + 2; }
    catch (std::runtime_error &) { sums[t] += 3; }
  }
  return nullptr;
}

int main()
{
  pthread_t th[4];
  for (long t = 0; t < 4; t++) pthread_create(&th[t], nullptr, run, (void *)t);
  for (int t = 0; t < 4; t++) pthread_join(th[t], nullptr);
  for (int t = 0; t < 4; t++) std::printf("thread %d: sum %d dtors %d\n", t, sums[t], dtors[t]);
  std::printf("uncaught %d\n", std::uncaught_exceptions());
  return 0;
}
