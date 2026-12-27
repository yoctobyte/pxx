#include <cstdio>
// a config whose ExtraData names the map it configures, hiding the base
// config's (llvm ValueMapTest SurvivesModificationByConfig:
// ValueMap<K, int, ModifyingConfig<K>> VM (&MapAddress))
template <class K> struct BaseConfig { struct ExtraData {}; };
template <class K, class V, class Config = BaseConfig<K>> class Map {
public:
  using ExtraData = typename Config::ExtraData;
  explicit Map(unsigned n = 64) : D(), N(n) {}
  explicit Map(const ExtraData &d, unsigned n = 64) : D(d), N(n + 1) {}
  ExtraData D;
  unsigned N;
};
template <class K> struct Modifying : BaseConfig<K> {
  typedef Map<K, int, Modifying<K>> **ExtraData;
};
template <class T> int run() {
  Map<T *, int, Modifying<T *>> *addr = nullptr;
  Map<T *, int, Modifying<T *>> vm(&addr);
  addr = &vm;
  Map<T *, int> plain;
  return (int)vm.N + (*vm.D == &vm) * 100 + (int)plain.N * 1000;
}
int main() { std::printf("%d\n", run<int>()); }
