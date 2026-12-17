// llvm AlignedCharArrayUnion: `char buffer[std::max({sizeof(Ts)...})]` in
// a class template that llvm::json::Value holds, the union naming types
// that hold a Value. The bound folds only once they are complete; the
// field was written as the std::max call, which C allows in no struct
// (ScopedPrinterTest). It is written as its value.
#include <algorithm>
#include <cstdio>
#include <string>
template <class T, class... Ts> struct Union {
  char buffer[std::max({sizeof(T), sizeof(Ts)...})];
};
struct Value;
template <class V> struct Vec { V *b, *e, *c; };
template <class K, class V> struct Map { struct Pair { K k; V v; } *buckets; unsigned n, t, nb; };
using Array = Vec<Value>;
using Object = Map<std::string, Value>;
struct Value {
  int kind;
  Union<bool, double, long, std::string, Array, Object> data;
};
int main()
{
  Value val;
  val.kind = 1;
  int n = 3;
  char vla[n * 2];
  std::printf("%zu %zu %zu\n", sizeof(Value), sizeof(val.data.buffer), sizeof(vla));
  return 0;
}
