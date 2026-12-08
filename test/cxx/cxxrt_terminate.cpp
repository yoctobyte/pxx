// The oracle for test/c_cxxrt_terminate.c: each way a C++ program ends in
// std::terminate, one per argument (each aborts, so one per run). The row
// compares stderr and the exit status with g++'s build of this file.
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <stdexcept>

static void f_noexcept() noexcept { throw 42; }

int main(int argc, char **argv)
{
  int k = argc > 1 ? std::atoi(argv[1]) : 0;
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  std::printf("start %d\n", k);
  if (k == 1) f_noexcept();                         // a throw escapes noexcept
  if (k == 2) throw std::runtime_error("boom");     // no handler at all
  if (k == 3) {
    try { throw std::runtime_error("x"); }
    catch (std::exception &) { std::terminate(); } // terminate inside a handler
  }
  if (k == 4) std::terminate();                     // no exception
  if (k == 5) {                                     // a rethrow with nothing caught
    try { throw; } catch (...) { std::printf("wrong\n"); }
  }
  std::printf("end\n");
  return 0;
}
