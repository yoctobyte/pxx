#include <cstdio>
namespace l {
template <typename T, typename Enable = void> struct fp {};
struct V { int x; };
template <> struct fp<V> { static void format(const V &v); };
}
void l::fp<l::V>::format(const V &v) { std::printf("%d\n", v.x); }
int main() { l::fp<l::V>::format(l::V{3}); }
