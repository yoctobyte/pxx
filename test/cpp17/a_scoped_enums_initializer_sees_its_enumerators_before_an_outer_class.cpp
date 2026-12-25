// A scoped enumeration's enumerator is in scope in the initializers after
// it and hides a name of the enclosing scope (llvm InstrProf.h: `enum
// class HashT : uint32_t { MD5, Last = MD5 };` beside the class llvm::MD5).
#include <cstdio>
#include <cstdint>
namespace N {
class MD5 { public: int x; };
const int Base = 40;
namespace IP {
enum class HashT : uint32_t { MD5, SHA = Base, Last = MD5 };
enum class E2 { A = 1, B = A + Base, C };
}
}
int main() { std::printf("%u %u %u %d %d\n", (unsigned)N::IP::HashT::Last, (unsigned)N::IP::HashT::SHA, (unsigned)N::IP::HashT::MD5, (int)N::IP::E2::B, (int)N::IP::E2::C); }
