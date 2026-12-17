// An enumerator in a template argument of a function declarator (parameter
// or return type) folds to its value: the parameter's std::array<unsigned,
// N / 4> is std::array<unsigned, 5>, the same type a caller names, with a
// size of 5. The shape of llvm's SHA1::final (std::array<uint32_t,
// HASH_LENGTH / 4> &, HASH_LENGTH a private enumerator).
#include <array>
#include <cstdint>
#include <cstdio>
enum { G = 20 };
class S {
public:
  enum E { N = 5 };
  std::array<uint8_t, 20> final();
  void plain(std::array<unsigned, N> &r) { std::printf("plain %zu\n", r.size()); }
  void global(std::array<unsigned, G / 4> &r) { std::printf("global %zu\n", r.size()); }
  std::array<unsigned, G / 4> ret();
private:
  enum { BLOCK_LENGTH = 64 };
  enum { HASH_LENGTH = 20 };
  struct { uint32_t State[HASH_LENGTH / 4]; } IS = {{1, 2, 3, 4, 5}};
  void final(std::array<uint32_t, HASH_LENGTH / 4> &r);
};
void S::final(std::array<uint32_t, HASH_LENGTH / 4> &r) {
  for (int i = 0; i < 5; ++i) r[i] = IS.State[i];
}
std::array<uint8_t, 20> S::final() {
  union { std::array<uint32_t, HASH_LENGTH / 4> h; std::array<uint8_t, HASH_LENGTH> b; } u;
  static_assert(sizeof(u.h) == sizeof(u.b), "size");
  final(u.h);
  return u.b;
}
std::array<unsigned, 5> S::ret() { return {}; }
int main() {
  S s;
  std::array<unsigned, 5> q{};
  s.plain(q);
  s.global(q);
  auto r = s.final();
  std::printf("%zu %d %d %zu %zu\n", sizeof(r), (int)r[0], (int)r[16], s.ret().size(), std::array<unsigned, S::N>().size());
}
