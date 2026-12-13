// An out-of-line definition whose parameter is an alias template-id
// (`sys::TimePoint<>`, an alias of time_point<system_clock, D>) defines the
// constructor declared in the class, even when sema has already made the
// declaration's parameter the time_point instance. A member alias of a class
// template instance resolved at parse time (Holder<St>::it, whose instance
// takes sizeof (St)) prepares St early. Unmatched, the definition was a
// second constructor and every call was ambiguous: llvm VirtualFileSystem.cpp:75,
// `return Status (In.getName (), ..., NewSize, ...)`.
#include <chrono>
#include <stdio.h>
namespace llvm {
namespace sys {
template <typename D = std::chrono::nanoseconds>
using TimePoint = std::chrono::time_point<std::chrono::system_clock, D>;
}
namespace vfs {
struct St {
  int n = 0;
  St () = default;
  St (int a, llvm::sys::TimePoint<> t);
  St (long a, llvm::sys::TimePoint<std::chrono::seconds> t);
  static St copy (const St &s);
};
}
}
template <class T> struct Holder {
  alignas (T) char b[sizeof (T)];
  using it = int;
};
using HIt = Holder<llvm::vfs::St>::it;
using namespace llvm;
using namespace llvm::vfs;
St::St (int a, sys::TimePoint<> t) : n (a) { (void) t; }
St::St (long a, sys::TimePoint<std::chrono::seconds> t) : n ((int) a * 10) { (void) t; }
St St::copy (const St &s) { return St (s.n + 1, sys::TimePoint<> ()); }
int main () {
  St s (3, sys::TimePoint<> ());
  St l (4L, sys::TimePoint<std::chrono::seconds> ());
  HIt h = 5;
  printf ("%d %d %d\n", St::copy (s).n, l.n, h);
}
