#include <cstdio>
// an operator found by unqualified lookup through a using-directive at
// global scope, from a class member inside an unnamed namespace, for an
// enum of another namespace (llvm HLSLRootSignatureDumpTest:
// using namespace llvm::hlsl::rootsig; then OS << Flags), beside an
// operator the global scope declares itself (gtest-message.h)
namespace ll {
struct Os {
  int n = 0;
  Os &operator<<(int v) { n += v; return *this; }
  Os &operator<<(const char *) { n += 1000; return *this; }
};
namespace dx { enum class Flags : unsigned { None = 0, Deny = 4 }; }
namespace hl { namespace rs {
Os &operator<<(Os &o, const dx::Flags &f) { o.n += 100 + (int)f; return o; }
}}
}
struct Secret;
void operator<<(const Secret &, int);   // gtest-message.h's
using namespace ll::hl::rs;
namespace {
struct Test { int body(); };
int Test::body() {
  ll::Os os;
  ll::dx::Flags f = ll::dx::Flags::Deny;
  os << f;
  os << 2;
  return os.n;
}
}
int main() { std::printf("%d\n", Test().body()); }
