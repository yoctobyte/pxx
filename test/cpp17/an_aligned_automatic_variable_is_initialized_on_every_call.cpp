// An aligned automatic variable with an initializer that is not a constant
// expression (`alignas (16) uint64_t acc[8] = {P3, P1, ...}`, P1 a static
// const) was emitted as a function-static behind a run-once guard: the
// aligned attribute made its storage text non-empty, which the emitter read
// as `static`. Its initializer ran on the first call only, and later calls
// started from the previous call's state (llvm xxhash.cpp's xxh3 long path;
// SupportTests xxhashTest.xxh3 and xxh3_128bits; frank's toy).
#include <cstdio>
#include <cstdint>
static const uint64_t P1 = 11400714785074694791ULL;
constexpr uint32_t P3 = 0xC2B2AE3D;
struct C { int v; C (int x) : v (x) {} };
static void bump (uint64_t *a) { for (int i = 0; i < 8; ++i) a[i] += i; }
static uint64_t f () {
  alignas (16) uint64_t acc[8] = {P3, P1, 2, 3, 4, 5, 6, 7};
  bump (acc);
  uint64_t r = 0;
  for (int i = 0; i < 8; ++i) r = r * 31 + acc[i];
  return r + ((uintptr_t) acc % 16);
}
static int g (int k) {
  alignas (32) static int calls = k;   // static: initialized once
  alignas (16) int loc = k * 2;        // automatic: every call
  alignas (16) C c (k);
  ++calls;
  return calls * 1000 + loc * 10 + c.v + (int) ((uintptr_t) &calls % 32) + (int) ((uintptr_t) &loc % 16);
}
int main () {
  uint64_t a = f (), b = f ();
  std::printf ("%llu %llu %d\n", (unsigned long long) a, (unsigned long long) b, (int) (a == b));
  int x = g (1), y = g (5);
  std::printf ("%d %d\n", x, y);
}
