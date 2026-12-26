// a wide literal keeps 4 bytes a unit; the constant evaluator read bytes,
// so L"abc"[1] was 0 (row wide_literals' static_assert warned)
#include <cstdio>
constexpr int at(const wchar_t *s, int i) { return s[i]; }
constexpr int at16(const char16_t *s, int i) { return s[i]; }
constexpr int at32(const char32_t *s, int i) { return s[i]; }
template <int V> struct K { static constexpr int v = V; };
int main() {
  std::printf("%d %d %d %d %d\n", K<at(L"abc", 1)>::v, K<at(L"abc", 3)>::v, K<at16(u"xyz", 2)>::v,
              K<at32(U"\U0001f600!", 0)>::v, K<L"hi"[1]>::v);
}
