// The oracle for test/c_cxxrt_exception_ptr.c: std::exception_ptr
// (current_exception, copies, rethrow_exception, make_exception_ptr) and a
// throw made the way libstdc++'s own compiled code throws (the
// __cxa_allocate_exception / __cxa_throw pair every `throw` becomes).
#include <cstdio>
#include <exception>
#include <stdexcept>

struct Counted {
  int v;
  ~Counted() { std::printf("~Counted %d\n", v); }
};

int main()
{
  std::exception_ptr p;
  std::printf("empty %d\n", (bool)p);
  try { throw std::runtime_error("kept"); }
  catch (...) { p = std::current_exception(); }
  std::printf("held %d\n", (bool)p);
  {
    std::exception_ptr q = p;      // a second reference
    p = nullptr;
    std::printf("moved %d %d\n", (bool)p, (bool)q);
    try { std::rethrow_exception(q); }
    catch (std::exception &e) { std::printf("rethrown: %s\n", e.what()); }
    try { std::rethrow_exception(q); }
    catch (std::runtime_error &e) { std::printf("again: %s\n", e.what()); }
  }
  std::printf("released\n");
  {
    std::exception_ptr c = std::make_exception_ptr(Counted{7});
    std::printf("made\n");
    try { std::rethrow_exception(c); }
    catch (Counted &k) { std::printf("caught Counted %d\n", k.v); }
    std::printf("handler done\n");
  }
  std::printf("ptr gone\n");
  try { throw std::logic_error("direct"); }
  catch (std::logic_error &e) { std::printf("direct: %s\n", e.what()); }
  std::printf("none %d\n", (bool)std::current_exception());
  return 0;
}
