// A member alias of a class template, found unqualified in a class
// derived from one of its concrete specializations, as a qualifier
// (`TT::s ()`, `TT::V v;`, `TT::value_type (3, 4)` with `using TT =
// Map<D>;` in Fix<D>): the instance's TT, Map<long>. pxx took the
// pattern's Map<D>, which stayed dependent: "a dependent name outside a
// template instantiation". llvm TrieRawHashMapTest's
// `TrieType::value_type (hash (N), N)` in a TEST_F of
// SimpleTrieHashMapTest<uint64_t> (reported by frank).
#include <array>
#include <cstddef>
#include <cstdio>
namespace bq {
template <class T, std::size_t N> struct Map {
  struct value_type { value_type (int h, T d) : h (h), d (d) {} int h; T d; };
  struct V { int h = 7; };
  static int s () { return (int) (sizeof (T) * 10 + N); }
};
template <typename D, std::size_t H = sizeof (long)> class Fix {
public:
  using HT = std::array<unsigned char, H>;
  using TT = Map<D, sizeof (HT)>;
};
using Small = Fix<short>;
struct T1 : Small {
  int go () { TT::value_type v = TT::value_type (3, 4); TT::V w; return v.h * 10 + (int) v.d + w.h * 100 + TT::s () * 1000; }
};
struct T2 : Fix<char, 2> { int go () { return T2::TT::s (); } };
int run () { std::printf ("%d %d\n", T1 ().go (), T2 ().go ()); return 0; }
}
int main () { return bq::run (); }
