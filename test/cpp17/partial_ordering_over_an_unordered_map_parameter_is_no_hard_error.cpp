// Partial ordering of f (const J &, unordered_map<K, V, H, E, A> &) against
// f (const J &, M &) substitutes unique types for K..A. That instantiated
// unordered_map over them, whose hash-caching default evaluated
// is_nothrow_invocable<const H &, const K &>: a hard error, not a failed
// ordering step (nlohmann/json from_json, unit-enum_keyed_maps).
#include <cstdio>
#include <unordered_map>
#include <string>
template <class J, class K, class V, class H, class E, class A> int f(const J &, std::unordered_map<K, V, H, E, A> &) { return 1; }
template <class J, class M> int f(const J &, M &) { return 2; }
struct H2 { template <class T> std::size_t operator()(T t) const noexcept { return (std::size_t)t; } };
int main() {
  std::unordered_map<int, std::string> a;
  std::unordered_map<long, int, H2> b;
  int c = 0;
  std::printf("%d %d %d\n", f(0, a), f(0, b), f(0, c));
}
