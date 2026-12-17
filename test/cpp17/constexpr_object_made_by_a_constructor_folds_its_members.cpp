// A constexpr object made by a user constructor folds in a template
// argument: obj.field is that field's mem-initializer under the
// constructor's arguments (a base field through the base's
// mem-initializer), and obj.size () runs on the object. The shape of
// llvm's `constexpr StringLiteral Content = "0123456789";` and
// SmallString<DefaultReadChunkSize + Content.size ()>.
#include <cstdio>
#include <cstddef>
struct SR {
  const char *Data = nullptr; size_t Length = 0;
  constexpr SR(const char *d, size_t l) : Data(d), Length(l) {}
  constexpr size_t size() const { return Length; }
  constexpr bool empty() const { return size() == 0; }
};
struct SL : SR { template <size_t N> constexpr SL(const char (&s)[N]) : SR(s, N - 1) {} };
struct P { int a, b; constexpr P(int x) : a(x * 2), b(x + 1) {} constexpr int sum() const { return a + this->b; } };
template <unsigned N> struct Buf { char b[N]; static constexpr unsigned cap = N; };
constexpr size_t K = 100;
constexpr P G(5);
int main() {
  constexpr SL C = "0123456789";
  constexpr SL Z = "";
  Buf<K + C.size()> b;
  std::printf("%u %zu %u %u\n", Buf<K + C.size()>::cap, sizeof(b), Buf<C.Length>::cap, Buf<1 + C.empty() + 2 * Z.empty()>::cap);
  std::printf("%u %u %u\n", Buf<G.a>::cap, Buf<G.b>::cap, Buf<G.sum()>::cap);
}
