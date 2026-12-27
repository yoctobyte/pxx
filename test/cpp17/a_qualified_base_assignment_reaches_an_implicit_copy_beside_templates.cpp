#include <cstdio>
#include <optional>
// a qualified call of a base's assignment operator, the base std::optional
// (its copy assignment defaulted or implicit): llvm cl::opt_storage
// `DataType::operator= (V)`, DataType = std::optional<unsigned long>
template <class DataType> struct storage : public DataType {
  DataType Default;
  template <class T> void setValue(const T &V, bool initial = false) {
    DataType::operator=(V);
    if (initial) Default = V;
  }
};
struct P { int a = 1; };
int main() {
  storage<std::optional<unsigned long>> s;
  std::optional<unsigned long> v = 42;
  s.setValue(v, true);
  storage<P> p; P q; q.a = 9; p.setValue(q);
  std::printf("%lu %d %d\n", *static_cast<std::optional<unsigned long> &>(s), (int)s.Default.has_value(), p.a);
}
