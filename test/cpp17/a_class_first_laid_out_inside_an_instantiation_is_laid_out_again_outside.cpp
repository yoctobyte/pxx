// A class whose layout fails while an instantiation is in progress (here
// R<Fix> takes sizeof (T), and ACU's bound std::max ({sizeof (T), sizeof
// (Ts)...}) does not fold yet) is laid out again later instead of keeping
// the failure: llvm BasicAliasAnalysisTest.cpp's SimpleAAQueryInfo, first
// laid out by gtest's SuiteApiResolver<BasicAATest>.
#include <algorithm>
#include <cstdio>
#include <optional>
#include <utility>
#include <type_traits>
template <typename T, typename... Ts> struct ACU {
  char buffer[std::max({sizeof(T), sizeof(Ts)...})];
};
template <class K, class V> struct Pair { K first; V second; };
template <class K, class V, unsigned N> struct SDM {
  using BucketT = V;
  struct LargeRep { BucketT *Buckets; unsigned Num; };
  unsigned Small : 1; unsigned NumEntries : 31; unsigned Tomb;
  ACU<BucketT, LargeRep> storage;
};
class AAQI {
public:
  struct CacheEntry { int Result; int Definitive; };
  using AliasCacheT = SDM<int, CacheEntry, 8>;
  AliasCacheT AliasCache;
  int Depth;
};
class SimpleAAQI : public AAQI { public: int x; };
class Fix {
  int a;
  struct TA { int a; SimpleAAQI AAQI; };
  TA An;
};
template <class T> struct R : T {
  using X = typename std::conditional<sizeof(T) != 0, int, void>::type;
  static X f() { return 1; }
};
int main() { std::printf("%d %zu\n", R<Fix>::f(), sizeof(R<Fix>)); }
