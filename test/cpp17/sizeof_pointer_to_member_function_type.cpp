// `T (Q::*)(...)` in sizeof/alignof or a cast is a type-id: it was taken for
// a functional cast `double (S6::...)` (llvm AlignOfTest).
#include <cstdio>
struct S6 { double f(); int m; };
namespace ns { struct Q { void g(int); }; }
int main()
{
  unsigned a = sizeof(double (S6::*)());
  unsigned b = alignof(double (S6::*)());
  unsigned c = sizeof(void (ns::Q::*)(int));
  unsigned d = sizeof(int S6::*);
  unsigned e = sizeof(double (*)(double));
  void (ns::Q::*pm)(int) = (void (ns::Q::*)(int))0;
  std::printf("%u %u %u %u %u %d\n", a, b, c, d, e, pm == nullptr);
  return 0;
}
