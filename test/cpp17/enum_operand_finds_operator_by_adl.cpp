// an operator on enumeration operands is looked up in the enumeration's
// namespace too ([basic.lookup.argdep]/2): std::ios::in | std::ios::binary
// from outside std is an openmode, so std::ifstream (path, mode) has a
// constructor (cmake's cmsys::ifstream fin(path, std::ios::in | std::ios::binary))
#include <cstdio>
#include <fstream>
#include <type_traits>
namespace ns {
enum E { A = 1, B = 4 };
inline constexpr E operator|(E a, E b) { return E(static_cast<int>(a) | static_cast<int>(b)); }
struct base { enum M { x = 2, y = 8 }; static const E in = A; static const E bin = B; };
inline base::M operator&(base::M a, base::M b) { return base::M(static_cast<int>(a) & static_cast<int>(b)); }
}
enum G { g1 = 1, g2 = 2 };
void take(ns::E m) { std::printf("E %d\n", (int)m); }
void take(int m) { std::printf("int %d\n", m); }
int main() {
  take(ns::A | ns::B);
  take(ns::base::in | ns::base::bin);
  take(g1 | g2);
  std::printf("%d\n", (int)std::is_same<decltype(ns::base::x & ns::base::y), ns::base::M>::value);
  std::printf("%d\n", (int)std::is_same<decltype(std::ios::in | std::ios::binary), std::ios::openmode>::value);
  std::ifstream f("/nonexistent/pxx", std::ios::in | std::ios::binary);
  std::printf("%d\n", (int)f.is_open());
  return 0;
}
