// an anonymous union at block scope: its members are names in the block
// (llvm SHA1::final / SHA256::final, `union { std::array<uint32_t, 5>
// HashResult; std::array<uint8_t, 20> ReturnResult; };` then
// `final(HashResult); return ReturnResult;`: "`HashResult` was not declared")
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
static void fill(std::array<uint32_t, 2> &a) { a[0] = 0x01020304; a[1] = 0x05060708; }
std::array<uint8_t, 8> get() {
  union {
    std::array<uint32_t, 2> HashResult;
    std::array<uint8_t, 8> ReturnResult;
  };
  static_assert(sizeof(HashResult) == sizeof(ReturnResult));
  fill(HashResult);
  return ReturnResult;
}
template <typename T> T low_half(unsigned long long v) {
  union { unsigned long long whole; T parts[sizeof(unsigned long long) / sizeof(T)]; };
  whole = v;
  return parts[0];
}
int counter() {
  static union { int hits; unsigned raw; };
  return ++hits + (int)(raw - (unsigned)hits);
}
int main() {
  auto r = get();
  struct { int a; } plain{5};
  union { float f; uint32_t bits; };
  f = 1.0f;
  counter();
  std::printf("%d %d %u %x %d %d\n", r[0], r[4], (unsigned)low_half<uint32_t>(0x1122334455667788ull), bits,
              counter(), plain.a);
  return 0;
}
