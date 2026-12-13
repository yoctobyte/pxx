// Default template arguments merge across declarations ([temp.param]/12): a
// function template forward-declared with a default and defined without
// one keeps the default. pxx let the definition compete alone, without it:
// llvm bit.h's `template <typename T, typename = enable_if_t<is_unsigned_v<T>>>
// T rotr (T, int);` defined as `template <typename T, typename> T rotr (...)`
// had no viable function for llvm::rotr<uint64_t> (x, 49) (Hashing.h:263).
#include <stdint.h>
#include <stdio.h>
#include <type_traits>
template <typename T, typename = std::enable_if_t<std::is_unsigned_v<T>>> constexpr T rotr (T V, int R);
template <typename T, typename = std::enable_if_t<std::is_unsigned_v<T>>> constexpr T rotl (T V, int R) {
  int N = sizeof (T) * 8;
  R = R % N;
  if (!R) return V;
  if (R < 0) return rotr (V, -R);
  return (V << R) | (V >> (N - R));
}
template <typename T, typename> constexpr T rotr (T V, int R) {
  int N = sizeof (T) * 8;
  R = R % N;
  if (!R) return V;
  if (R < 0) return rotl (V, -R);
  return (V >> R) | (V << (N - R));
}
template <typename T, int N = 3> T addn (T);
template <typename T, int N> T addn (T v) { return v + N; }
template <typename T, typename U = long> U widen (T);
template <typename T, typename U> U widen (T v) { return (U) v * 2; }
int main () {
  uint64_t s = 7;
  printf ("%llx %llx %llx %d %ld\n", (unsigned long long) rotr<uint64_t> (s ^ 0xb492b66fbe98f273ULL, 49),
          (unsigned long long) rotl (s, 3), (unsigned long long) rotl (s, -3), addn (1), (long) widen (21));
}
