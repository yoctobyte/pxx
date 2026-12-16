#include <cstdio>
int D = 5;
namespace n {
__attribute__((visibility("hidden")))
__attribute__((weak)) int *V = &D;
int W2 __attribute__((weak)) = 3;
}
int main() { std::printf("%d %d\n", *n::V, n::W2); }
