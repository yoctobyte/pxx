// std::call_once and std::async store through libstdc++'s thread-locals
// __once_callable and __once_call. An executable linked by pxx refused them
// ("undefined reference to extern variable"): it had no import for a
// library's thread-local. Now an 8-byte slot takes the offset ld.so writes
// (R_X86_64_TPOFF64), read initial-exec style.
#include <cstdio>
#include <future>
#include <mutex>
#include <thread>
#include <vector>

static std::once_flag flag;
static int inits = 0;
static std::once_flag per[4];
static int hits[4];

static void init() { inits++; }

int main() {
  std::vector<std::thread> ts;
  for (int i = 0; i < 4; i++)
    ts.emplace_back([i] {
      std::call_once(flag, init);
      std::call_once(per[i], [i] { hits[i] += 10 + i; });
      std::call_once(per[i], [i] { hits[i] += 1000; });
    });
  for (auto &t : ts) t.join();
  std::call_once(flag, init);
  std::printf("inits %d hits %d %d %d %d\n", inits, hits[0], hits[1], hits[2], hits[3]);

  auto f = std::async(std::launch::async, [] { return 6 * 7; });
  auto d = std::async(std::launch::deferred, [] { return 5; });
  std::promise<int> p;
  std::future<int> g = p.get_future();
  std::thread setter([&p] { p.set_value(9); });
  std::printf("async %d deferred %d promise %d\n", f.get(), d.get(), g.get());
  setter.join();

  std::packaged_task<int(int)> task([](int x) { return x * 3; });
  std::future<int> h = task.get_future();
  std::thread(std::move(task), 14).join();
  std::printf("task %d\n", h.get());
  return 0;
}
