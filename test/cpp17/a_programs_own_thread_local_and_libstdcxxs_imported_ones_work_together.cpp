// The program's own thread_local (in its PT_TLS block) and libstdc++'s
// __once_callable / __once_call (imported through R_X86_64_TPOFF64 slots)
// are both reached through fs, in the main thread and in four others.
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>
thread_local int mine = 7;
static std::once_flag flag;
static int inits = 0;
int main() {
  std::vector<std::thread> ts;
  int seen[4] = {0, 0, 0, 0};
  for (int i = 0; i < 4; i++)
    ts.emplace_back([i, &seen] {
      mine += i;
      std::call_once(flag, [] { inits++; });
      seen[i] = mine;
    });
  for (auto &t : ts) t.join();
  std::printf("%d %d %d %d %d %d\n", inits, mine, seen[0], seen[1], seen[2], seen[3]);
}
