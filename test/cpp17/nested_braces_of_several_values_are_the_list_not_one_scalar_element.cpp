// A nested braced list of several values is not an element of an
// initializer_list<scalar>: the initializer-list constructor is not
// viable, and the inner braces initialize the vector in the next phase.
// One value (or none) in the inner braces still makes one element.
#include <cstdint>
#include <cstdio>
#include <vector>
enum E { A, B, C };
int main() {
  std::vector<std::uint8_t> bytes = {{0xCA, 0xFE, 0xBA, 0xBE}};
  std::vector<int> v{{1, 2, 3}};
  std::vector<int> one{{7}};
  std::vector<int> zero{{}};
  std::vector<E> es{{A, C}};
  std::vector<const char *> ps{{"x", "y"}};
  std::vector<std::vector<int>> nested{{1, 2, 3}};
  std::printf("%zu %x | %zu %d | %zu %d | %zu %d | %zu %d | %zu %s | %zu %zu\n", bytes.size(), bytes[3], v.size(), v[2],
              one.size(), one[0], zero.size(), zero[0], es.size(), (int)es[1], ps.size(), ps[1], nested.size(),
              nested[0].size());
}
