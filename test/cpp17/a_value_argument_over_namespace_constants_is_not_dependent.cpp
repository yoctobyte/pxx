// A value argument that is an expression over enumerators and constants
// no template encloses (`Last + 1`, `static_cast<size_t> (E::N)`) is as
// concrete as a literal under any substitution. Taken as dependent, the
// constraints on tuple's and optional's constructors were not checked and
// two were viable (llvm InstrProf.cpp's unique_ptr<array<..., IPVK_Last -
// IPVK_First + 1>>, MLInlineAdvisor's optional<InlineCostFeatures>).
#include <array>
#include <cstdio>
#include <memory>
#include <optional>
#include <tuple>
enum K { First = 0, Last = 2 };
enum class FI : unsigned long { a, b, N };
template <unsigned long N> struct B { int b[N]; };
using F = std::array<int, static_cast<unsigned long>(FI::N)>;
using VP = std::array<int, Last - First + 1>;
std::optional<F> get() { F f{}; f[1] = 4; return f; }
int main() {
  std::tuple<int, B<Last + 1>> t;
  std::unique_ptr<VP> p = std::make_unique<VP>();
  auto o = get();
  const auto &c = o;
  std::printf("%zu %d %zu %zu\n", c->size(), (*c)[1], p->size(), sizeof(std::get<1>(t)));
}
