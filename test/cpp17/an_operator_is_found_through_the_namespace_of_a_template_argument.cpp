#include <cstdio>
#include <utility>
// ADL through a template argument's namespace from a template in an
// unnamed namespace: `OS << ' ' << E` with E a detail::Pair<orc::Sym,
// Flags> finds orc's operator<< for Map::value_type (llvm Orc
// DebugUtils.cpp's SequencePrinter over a SymbolFlagsMap)
namespace ll {
struct Os { int n = 0; };
inline Os &operator<<(Os &o, char) { o.n += 1; return o; }
struct Flags { int f = 3; };
namespace detail {
template <typename K, typename V> struct Pair : std::pair<K, V> {};
}
template <typename K, typename V> struct Map {
  using value_type = detail::Pair<K, V>;
  value_type b[2];
  const value_type *begin() const { return b; }
  const value_type *end() const { return b + 2; }
};
namespace orc {
struct Sym { int id = 5; };
using FlagsMap = Map<Sym, Flags>;
Os &operator<<(Os &o, const FlagsMap::value_type &kv);
Os &operator<<(Os &o, const FlagsMap &m);
}
}
namespace {
template <typename Seq> struct Printer {
  const Seq &S;
  void printTo(ll::Os &OS) const { for (auto &E : S) OS << ' ' << E; }
};
template <typename Seq> ll::Os &operator<<(ll::Os &o, const Printer<Seq> &p) { p.printTo(o); return o; }
}
namespace ll { namespace orc {
Os &operator<<(Os &o, const FlagsMap::value_type &kv) { o.n += kv.first.id * 10 + kv.second.f; return o; }
Os &operator<<(Os &o, const FlagsMap &m) { return o << Printer<FlagsMap>{m}; }
} }
int main() { ll::Os o; ll::orc::FlagsMap m; ll::orc::operator<<(o, m); std::printf("%d\n", o.n); }
