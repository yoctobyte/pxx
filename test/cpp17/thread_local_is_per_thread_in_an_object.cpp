// thread_local / __thread variables are per thread. pxx dropped the storage
// class when it lowered C++ to C, so every thread shared one object, and the
// extern reference to libstdc++'s __once_callable (std::call_once) was a
// non-TLS one that ld refused. Built with -c and linked by g++.
#include <cstdio>
#include <mutex>
#include <thread>
thread_local int counter = 5;
struct S { static thread_local int m; };
thread_local int S::m = 100;
static std::once_flag flag;
static int once_hits = 0;
int bump() { thread_local int calls = 0; return ++calls; }
int main() {
  int worker[3] = {0, 0, 0};
  counter = 50; S::m = 7; bump(); bump();
  std::thread th([&] {
    worker[0] = counter;
    worker[1] = S::m;
    worker[2] = bump();
    std::call_once(flag, [] { once_hits++; });
  });
  th.join();
  std::call_once(flag, [] { once_hits++; });
  std::printf("%d %d %d | %d %d %d | %d\n", worker[0], worker[1], worker[2], counter, S::m, bump(), once_hits);
  return 0;
}
