// is_trivially_destructible<M> prepares M; M's member getOrNone returns
// std::optional<M>, which was instantiated then, while the trait was still
// being cloned: _Optional_payload<M>'s default read the unfinished trait,
// kept one argument, and was memoized broken (llvm LICM.cpp,
// AliasSetTracker.cpp: no constructor of _Optional_payload takes 2).
#include <cstdio>
#include <optional>
#include <type_traits>
struct M {
  const void *p; unsigned long s;
  static std::optional<M> getOrNone(int k);
  explicit M(const void *q, unsigned long z) : p(q), s(z) {}
  M() : p(nullptr), s(0) {}
};
bool g() { return std::is_trivially_destructible<M>::value; }
std::optional<M> f(const M &m) { return m; }
std::optional<M> M::getOrNone(int k) { if (k) return M(nullptr, k); return std::nullopt; }
int main() { M m(nullptr, 5); std::printf("%lu %d %d\n", f(m)->s, (int)M::getOrNone(0).has_value(), (int)g()); }
