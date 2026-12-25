#include <cstdio>
#include <cstdint>
#include <cstring>
template <class F> unsigned long call(F &&f) { return f((unsigned long)0) + f((unsigned)0); }
int main() {
  const unsigned char B[8] = {1, 2, 3, 4, 5, 6, 7, 8};
  unsigned long r = call([&](auto X) {
    using XTy = decltype(X);
    alignas(XTy) uint8_t W[sizeof(X)];
    std::memcpy(W, B, sizeof(W));
    XTy v; std::memcpy(&v, W, sizeof(v));
    return (unsigned long)sizeof(W) * 1000 + alignof(decltype(W)) + (unsigned long)(v & 0xff);
  });
  std::printf("%lu\n", r);
}
