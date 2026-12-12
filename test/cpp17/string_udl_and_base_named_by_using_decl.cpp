// `"abc"_s` calls operator""_s("abc", 3) (mangled li2_s), and a base named
// by a using-declaration of a type (`using std::string_view;`) is that type
// in a mem-initializer: cmake's cm::static_string_view
#include <cstdio>
#include <cstddef>
#include <string_view>
namespace cm { using std::string_view; }
namespace cm {
class ssv : public string_view {
  ssv(string_view v) : string_view(v) {}
  friend ssv operator"" _s(const char* data, std::size_t size);
};
inline ssv operator"" _s(const char* data, std::size_t size) { return string_view(data, size); }
}
using cm::operator"" _s;
struct Pair { const char* p; std::size_t n; };
Pair operator""_pr(const char* d, std::size_t n) { return Pair{d, n}; }
int main() {
  cm::ssv a = "hello"_s;
  cm::ssv b = "ab" "cde"_s;
  Pair c = ""_pr;
  std::printf("%zu %.*s %zu %zu\n", a.size(), int(a.size()), a.data(), b.size(), c.n);
  return 0;
}
