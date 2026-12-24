// return "abc"; to a class whose constructor takes const char (&)[N]: the
// literal stays an array. It was decayed to const char * first, and in a
// member function there was no viable constructor (llvm StringLiteral,
// TelemetryTest's name () override).
#include <cstdio>
#include <cstddef>
struct SR { const char *D; size_t L; constexpr SR(const char *d, size_t l) : D(d), L(l) {} };
class SL : public SR {
public:
  template <size_t N> constexpr SL(const char (&s)[N]) : SR(s, N - 1) {}
};
struct A { SL name() const { return "abc"; } };
struct B { SL name() { return "abcd"; } };
SL f() { return "ab"; }
int main() { std::printf("%d %d %d\n", (int)A().name().L, (int)B().name().L, (int)f().L); }
