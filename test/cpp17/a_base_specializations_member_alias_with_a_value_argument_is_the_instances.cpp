// A member alias of a class template whose type names the parameters only
// through a value argument (`using HT = std::array<unsigned char, H>;`),
// found unqualified in a class derived from a concrete specialization:
// the instance's array<unsigned char, 8>. pxx took the pattern's
// array<unsigned char, H>, a different type, and `HT h = hash (5);` had
// "no constructor of `array` takes std::array". llvm TrieRawHashMapTest's
// `HashType Hash = hash (N);` (reported by frank).
#include <array>
#include <cstddef>
#include <cstdio>
namespace va {
template <typename D, std::size_t H = sizeof (long)> struct Fix {
  using HT = std::array<unsigned char, H>;
  static HT hash (int n) { HT h{}; h[0] = (unsigned char) n; return h; }
};
struct T : Fix<long> { int go () { HT h = hash (5); return h[0] + (int) h.size () * 10; } };
struct U : Fix<char, 3> { int go () { HT h = hash (2); return h[0] + (int) sizeof (HT) * 10; } };
int run () { std::printf ("%d %d\n", T ().go (), U ().go ()); return 0; }
}
int main () { return va::run (); }
